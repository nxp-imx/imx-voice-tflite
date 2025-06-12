/*
 * Copyright 2025 NXP
 */

#ifndef __SignalProcessor_VoiceAEC_h__
#define __SignalProcessor_VoiceAEC_h__

#include "SignalProcessorImplementation.h"

#include <iostream>
#include <string>
#include <alsa/asoundlib.h>
#include <vector>
#include <exception>
#include "aec_wrap.h"

#define SAMPLE_RATE 16000
#define PERIOD_SIZE 512
#define MIC_CHANNELS 1
#define SPEAKER_CHANNELS 2

namespace SignalProcessor {
	typedef enum {
		MACHINE_UNKNOWN = 0,
		MACHINE_IMX95,
		MACHINE_IMX94,
	} MachineInfo;

	class SignalProcessor_VoiceAEC : public SignalProcessor::SignalProcessorImplementation {

		voice_tflite_aec_t voice_aec;

		enum class VoiceAECSignalProcessorState {
			closed,
			opened,
			filtering
		};

		//Define structure for circular buffer
		typedef struct {
			char *samples;
			int32_t head, tail;
			size_t size, num_entries;
		} queue;

		//Signal processor customization, we "need" these for the implementation
		static const std::string _jsonConfigDescription; //JSON configuration
		VoiceAECSignalProcessorState _state; //State identifier
		size_t _sampleSize; //Size of samples in bytes. Parameter derived out of _sampleFormat variable
		int32_t _sampleRate; //Selected sample rate.
		snd_pcm_format_t _sampleFormat = SND_PCM_FORMAT_S32_LE; //Selected sample format. The number should correspond to ALSA formats
		int32_t _periodSize; //Selected period size
		int32_t _inputChannelsCount; //Selected input channels count
		int32_t _referenceChannelsCount; //Selected reference channels count
		int32_t _channel2output; //Input channel selected as output. Must be in range of _inputChannelsCount indexed from 0 to (_inputChannelsCount - 1)
		int32_t framesize_in;
		int32_t framesize_out;

		//These variables are needed if resampling is enabled
		int32_t framesize_in_mic;
		int32_t framesize_in_ref;

		uint32_t heap_size;
		void *heap_memory;
		uint32_t scratch_size;
		void *scratch_memory;

		int32_t sizeBuffDelay; //Number of bytes should be changed carefully depending on delay samples
		int32_t delaySamples;  //Delay in number of samples
		queue circularBuffDelay; //Circular buffer for delay
		bool debugEnable;

		int16_t **ref_in; //Input reference buffer
		int16_t **mic_in; //Input mic buffer

		int32_t iteration;
		int32_t disable_trigger_frame_counter;

		//Create audio files for delay debuggin
		bool fid_delay_files_open;
		int32_t num_delay_files;
		MachineInfo machine_info;

		void setDefaultSettings(void); //Sets the signal processors settings to default values.
		void setConfigSettings(void); //Sets to Config.ini values.

		//Functions for delay buffer
		void initQueue(queue *q, size_t samples_delay, size_t maxSize);
		void queueDestroy(queue *q);
		void enqueue(queue *q, const char *samples_ref, size_t sizeBuff);
		void dequeue(queue *q, char *samples, size_t sizeBuff);

		int32_t sendBufferToWakeWordEngine(void *buffer, int32_t length, int32_t iteration, int32_t enable_triggering);
		int32_t getKeyWordOffsetFromWakeWordEngine(void);

	public:
		//Construtor, initializes internal resources
		SignalProcessor_VoiceAEC(void);

		//This set of functions come from the base class and we need to implement them all
		int32_t openProcessor(const std::unordered_map<std::string, std::string> *settings = nullptr);
		int32_t closeProcessor(void);
		int32_t processSignal(const char *nChannelMicBuffer, size_t micBufferSize,
			const char *nChannelRefBuffer, size_t refBufferSize,
			char *cleanMicBuffer, size_t cleanMicBufferSize);

		//Returns the complete configuration space in JSON fromat
		const std::string & getJsonConfigurations(void) const override;

		//Set of functions returning the basic features supported by the signal processor.
		int32_t getSampleRate(void) const override;
		int32_t getPeriodSize(void) const override;
		int32_t getInputChannelsCount(void) const override;
		int32_t getReferenceChannelsCount(void) const override;
		const char *getSampleFormat(void) const override;

		uint32_t getVersionNumber(void) const override;
	};

}
#endif
