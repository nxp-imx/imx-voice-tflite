/* SPDX-License-Identifier: BSD-3-Clause
 * Copyright 2025 NXP
 **********************************************/

#include <sys/time.h>

#include "tensorflow/lite/c/c_api_types.h"
#include "tensorflow/lite/c/common.h"
#include "tensorflow/lite/core/interpreter_builder.h"
#include "tensorflow/lite/interpreter.h"
#include "tensorflow/lite/kernels/register.h"
#include "tensorflow/lite/model_builder.h"
#include "tensorflow/lite/optional_debug_tools.h"
#include "tensorflow/lite/profiling/profile_buffer.h"
#include "tensorflow/lite/profiling/profiler.h"
#include "tensorflow/lite/schema/schema_generated.h"
#include "tensorflow/lite/string_type.h"
#include "tensorflow/lite/tools/command_line_flags.h"
#include "tensorflow/lite/tools/delegates/delegate_provider.h"
#include "tensorflow/lite/tools/tool_params.h"
#include "tensorflow/lite/delegates/external/external_delegate.h"

#include "aec_model_model_data.h"
#include "aec_wrap.h"

struct aec_internal {
	std::unique_ptr<tflite::Interpreter> interpreter;
	tflite::ops::builtin::BuiltinOpResolver *resolver;
	uint8_t *tensor_arena;
	int tensor_arena_size;
	int16_t *input_buffer_lpb;
	int16_t *input_buffer_mic;
	int16_t *out_buffer;
};

int aec_getmemsize(voice_tflite_aec_t *aec)
{
	return 128 * 1024;
}

int aec_init(voice_tflite_aec_t *aec)
{
	const tflite::Model* model = ::tflite::GetModel(g_aec_model_model_data);
	constexpr int tensor_arena_size = 32 * 1024;
	struct aec_internal *aec_internal;

	aec_internal = (struct aec_internal *)aec->pPrivateDataNext;
	aec->FreePrivateDataSize -= sizeof(struct aec_internal);
	aec->pPrivateDataNext = (char *)aec->pPrivateDataNext + sizeof(struct aec_internal);

	aec_internal->resolver = new tflite::ops::builtin::BuiltinOpResolver;

	aec_internal->tensor_arena = (uint8_t *)aec->pPrivateDataNext;
	aec->FreePrivateDataSize -= tensor_arena_size;
	aec->pPrivateDataNext = (char *)aec->pPrivateDataNext + tensor_arena_size;

	tflite::InterpreterBuilder(model, *aec_internal->resolver)(&aec_internal->interpreter);
	if (!aec_internal->interpreter) {
		return -1;
	}

	aec_internal->interpreter->AllocateTensors();

	aec->framesize_in = 128;
	aec->framesize_out = 128;

	aec_internal->input_buffer_lpb = (int16_t *)aec->pPrivateDataNext;
	aec->FreePrivateDataSize -= 512 * 2;
	aec->pPrivateDataNext = (char *)aec->pPrivateDataNext + 512 * 2;

	aec_internal->input_buffer_mic = (int16_t *)aec->pPrivateDataNext;
	aec->FreePrivateDataSize -= 512 * 2;
	aec->pPrivateDataNext = (char *)aec->pPrivateDataNext + 512 * 2;

	aec_internal->out_buffer = (int16_t *)aec->pPrivateDataNext;
	aec->FreePrivateDataSize -= 512 * 2;
	aec->pPrivateDataNext = (char *)aec->pPrivateDataNext + 512 * 2;

	return 0;
}

int aec_process(voice_tflite_aec_t *aec, int16_t* ref_in, int16_t* mic_in, int16_t* out)
{
	struct timeval tv0, tv1;
	struct aec_internal *aec_internal = (struct aec_internal *)aec->pPrivateDataBase;

	TfLiteTensor* input0 = aec_internal->interpreter->input_tensor(0);  /*mic*/
	TfLiteTensor* input1 = aec_internal->interpreter->input_tensor(1);
	TfLiteTensor* input2 = aec_internal->interpreter->input_tensor(2);  /*lpb*/

	TfLiteTensor* output0 = aec_internal->interpreter->output_tensor(0);
	TfLiteTensor* output1 = aec_internal->interpreter->output_tensor(1);

	for (int i = 0; i < 384; i++) {
 		aec_internal->input_buffer_lpb[i] = aec_internal->input_buffer_lpb[128 + i];
		aec_internal->input_buffer_mic[i] = aec_internal->input_buffer_mic[128 + i];
	}

	for (int i = 384; i < 512; i++) {
		aec_internal->input_buffer_lpb[i] = ref_in[i - 384];
		aec_internal->input_buffer_mic[i] = mic_in[i - 384];
	}

	for (int i = 0; i < 512; i++) {
		input2->data.f[i] = (float)aec_internal->input_buffer_lpb[i];
		input0->data.f[i] = (float)aec_internal->input_buffer_mic[i];
	}

	if (aec->profile)
		gettimeofday(&tv0, NULL);
	TfLiteStatus invoke_status = aec_internal->interpreter->Invoke();
	if (aec->profile)
		gettimeofday(&tv1, NULL);
	if (invoke_status != kTfLiteOk) {
		return -1;
	}

	if (aec->profile)
		printf("time %ld\n", (tv1.tv_sec - tv0.tv_sec) * 1000000 + tv1.tv_usec - tv0.tv_usec);
	for (int i = 0; i < 384; i++)
		aec_internal->out_buffer[i] = aec_internal->out_buffer[128 + i];

	for (int i = 384; i < 512; i++)
		aec_internal->out_buffer[i] = 0;

	for (int i = 0; i < 512; i++)
		aec_internal->out_buffer[i] += (int16_t)output1->data.f[i];

	memcpy(input1->data.f, output0->data.f, 2 * 128 * 2 * 4);

	for (int i = 0; i < 128; i++)
		out[i] = aec_internal->out_buffer[i];

	return 0;
}
