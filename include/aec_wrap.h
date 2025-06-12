/* SPDX-License-Identifier: BSD-3
 * Copyright 2025 NXP.
 */

#ifndef AEC_WRAP_H
#define AEC_WRAP_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct voice_tflite_aec_s {
	uint32_t major;
	uint32_t minor;
	bool profile;

	void *pPrivateDataBase;
	void *pPrivateDataNext;
	uint32_t FreePrivateDataSize;
	uint32_t count_malloc_bytes;

	uint32_t framesize_in;
	uint32_t framesize_out;
} voice_tflite_aec_t;

int aec_getmemsize(voice_tflite_aec_t *aec);
int aec_init(voice_tflite_aec_t *aec);
int aec_process(voice_tflite_aec_t *aec, int16_t *ref_in, int16_t *mic_in, int16_t *out);

#ifdef __cplusplus
}
#endif

#endif
