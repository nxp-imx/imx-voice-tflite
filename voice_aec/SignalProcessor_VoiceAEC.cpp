/*
 * Copyright 2022-2024 NXP
 */


#include "SignalProcessor_VoiceAEC.h"
#include <string>

namespace SignalProcessor {

	const std::string SignalProcessor_VoiceAEC::_jsonConfigDescription =
		"{\n\
            \"default_config\" : {\n\
            \"sample_rate\" : -1,\n\
            \"sample_format\" : S32_LE,\n\
            \"period_size\" : 800,\n\
            \"input_channels\" : 4,\n\
            \"ref_channels\" : 2,\n\
            \"channel2output\" : 0\n\
        },\n\
        \"valid_options\" : {\n\
            \"sample_format\" : [\"string\", \"enum\", [\"S8\", \"U8\", \"S16_LE\", \"S16_BE\", \"U16_LE\", \"U16_BE\", \"S24_LE\", \"S24_BE\", \"U24_LE\", \"U24_BE\", \"S32_LE\", \"S32_BE\", \"U32_LE\", \"U32_BE\", \"FLOAT_LE\", \"FLOAT_BE\", \"FLOAT64_LE\", \"FLOAT64_BE\"]],\n\
            \"period_size\" : [\"int\", \"range\", 0, 4096,\n\
            \"input_channels\" : [\"int\", \"range\", 1, 1024],\n\
            \"channel2output\" : [\"int\", \"range\", 0, \"input_channels_max\"]\n\
        }\n}";

	//Construtor, initializes internal resources
	SignalProcessor_VoiceAEC::SignalProcessor_VoiceAEC() : _state(VoiceAECSignalProcessorState::closed),
		sizeBuffDelay{ 128000 }, iteration{ 0 }, heap_size{ 0 }, scratch_size{ 0 }, heap_memory{nullptr},
		scratch_memory{ nullptr }, ref_in{ nullptr }, mic_in{ nullptr }, disable_trigger_frame_counter{0},
		num_delay_files{ 0 }, fid_delay_files_open{false}, debugEnable{ false }{

		setDefaultSettings(); //Initialize the _signalProcessorSettings to default values
	}

	int32_t SignalProcessor_VoiceAEC::openProcessor(const std::unordered_map<std::string, std::string>* settings) {
		int32_t status;

		if (VoiceAECSignalProcessorState::closed != this->_state) {
			std::cout << "Instance is already opened! It needs to be closed first." << std::endl;
			return -1;
		}

		// Overwrite default settings in case the user provided his own configuration
		if (nullptr != settings) {
			std::string format = settings->at("sample_format");
			snd_pcm_format_t formatValue = snd_pcm_format_value(format.c_str());
			if (SND_PCM_FORMAT_UNKNOWN != formatValue) {
				this->_sampleFormat = formatValue;
				/* Get the size of bytes for one sample for given format */
				this->_sampleSize = snd_pcm_format_size(this->_sampleFormat, 1);
			}
			else {
				closeProcessor();
				throw; /* TODO throw some meaningful exception */
			}

			this->_channel2output = stoi(settings->at("channel2output"));
			this->_inputChannelsCount = stoi(settings->at("input_channels"));
			this->_periodSize = stoi(settings->at("period_size"));
			this->machine_info = (MachineInfo)stoi(settings->at("machine_info"));
		}

		setConfigSettings();

		//Allocate memory
		uint32_t heap_req_bytes = aec_getmemsize(&voice_aec);
		void* heap_memory = malloc(heap_req_bytes);
		if (heap_memory == NULL) {
			printf("VoiceAEC_Create: failed to allocate for heap_memory\n");
			return -1;
		}

		/*
		* VoiceAEC Version and configuration
		*/
		voice_aec.pPrivateDataBase = heap_memory;
		voice_aec.pPrivateDataNext = heap_memory;
		voice_aec.FreePrivateDataSize = heap_req_bytes;
		voice_aec.count_malloc_bytes = heap_req_bytes;
		voice_aec.profile = false;

		status = aec_init(&voice_aec);
		framesize_in = voice_aec.framesize_in;
		framesize_out = voice_aec.framesize_out;

		//Map mic_in pointers to mic buffer
		framesize_in_mic = framesize_in;
		int16_t* mic_buffer = (int16_t*)malloc(sizeof(int16_t) * framesize_in_mic * this->_inputChannelsCount);
		mic_in = (int16_t**)malloc(sizeof(int16_t*) * this->_inputChannelsCount);
		for (int32_t imic = 0; imic < this->_inputChannelsCount; imic++) {
			mic_in[imic] = mic_buffer + imic * framesize_in_mic;
		}

		//Map ref_in pointers to ref buffer
		framesize_in_ref = framesize_in;
		int16_t* ref_buffer = (int16_t*)malloc(sizeof(int16_t) * framesize_in_ref * this->_referenceChannelsCount);
		ref_in = (int16_t**)malloc(sizeof(int16_t*) * this->_referenceChannelsCount);
		for (int32_t ispk = 0; ispk < this->_referenceChannelsCount; ispk++) {
			ref_in[ispk] = ref_buffer + ispk * framesize_in_ref;
		}

		//Initialize buffer for delay
		initQueue(&circularBuffDelay, this->delaySamples, sizeBuffDelay);

		//Initialize buffer for delay
		if(this->debugEnable)
			std::cout << "->SAVING AUDIO FILES FOR DELAY DEBUG ACTIVATED<-" << std::endl;

		/*
		 * We can check the validity of settings here
		*/

		// Check that the selected output channel is in range of available channels
		if (this->_channel2output >= this->_inputChannelsCount)
			throw; /* TODO throw some meaningful exception */

		// To avoid opening the signal processor multiple times, we set a "state"
		this->_state = VoiceAECSignalProcessorState::opened;

		return 0;
	}

	int32_t SignalProcessor_VoiceAEC::closeProcessor() {

		if (VoiceAECSignalProcessorState::filtering != this->_state) {

			//Deallocate internal resources
			free(heap_memory);
			free(scratch_memory);
			free(mic_in);
			free(ref_in);
			setDefaultSettings();
			this->_state = VoiceAECSignalProcessorState::closed;
			return 0;
		}

		return -1;
	}

	int32_t SignalProcessor_VoiceAEC::processSignal(const char* nChannelMicBuffer, size_t micBufferSize,
		const char* nChannelRefBuffer, size_t refBufferSize,
		char* cleanMicBuffer, size_t cleanMicBufferSize) {

		int32_t status;
		//Lets check that the size of buffer matches the input settings. Provided size must match the configured
		size_t expectedBufferSize = this->_inputChannelsCount * this->_periodSize * this->_sampleSize;
		if (micBufferSize != expectedBufferSize) {
			std::cout << "Input buffer size doesn't match. Expected: " << expectedBufferSize << "; Got: " << micBufferSize << std::endl;
			return -1;
		}

		expectedBufferSize = this->_referenceChannelsCount * this->_periodSize * this->_sampleSize;
		if (refBufferSize != expectedBufferSize) {
			std::cout << "Reference buffer size doesn't match. Expected: " << expectedBufferSize << "; Got: " << refBufferSize << std::endl;
			return -2;
		}

		expectedBufferSize = this->_periodSize * this->_sampleSize;
		if (cleanMicBufferSize != expectedBufferSize) {
			std::cout << "output buffer size doesn't match" << std::endl;
			return -3;
		}

		iteration++;

		const int32_t framerate_out = this->_sampleRate / framesize_out;

		// Let's process the signal - meaning copy the selected channel to output.
		this->_state = VoiceAECSignalProcessorState::filtering;
		int32_t shift = this->_inputChannelsCount * this->_sampleSize;

		char* pcleanMicBuffer = cleanMicBuffer;
		const char* pnChannelMicBuffer = nChannelMicBuffer;
		const char* pnChannelRefBuffer = nChannelRefBuffer;

		//Copy pnChannelRefBuffer to circularBuffDelay
		enqueue(&circularBuffDelay, pnChannelRefBuffer, refBufferSize);
		//Get samples from circularBuffDelay which has the delayed samples
		char* tmp_delayedRefBuffer = (char*)malloc(refBufferSize);
		char* delayedRefBuffer = tmp_delayedRefBuffer;
		dequeue(&circularBuffDelay, delayedRefBuffer, refBufferSize);

		int16_t* tmp_buf = (int16_t *)malloc(framesize_out * sizeof(int16_t));

		for (int32_t j = 0; j < this->_periodSize / framesize_in_mic; j++) {

			//rdsp_pcm_to_float(delayedRefBuffer, ref_in, framesize_in_ref, this->_referenceChannelsCount, this->_sampleSize);
			//rdsp_pcm_to_float(pnChannelMicBuffer, mic_in, framesize_in_mic, this->_inputChannelsCount, this->_sampleSize);
			int32_t *ptr_ref = (int32_t *)delayedRefBuffer;
			int32_t *ptr_mic = (int32_t *)pnChannelMicBuffer;
			for (int32_t i = 0; i < framesize_in_mic; i++) {
				ref_in[0][i] = (int16_t)(ptr_ref[0] >> 16);
				mic_in[0][i] = (int16_t)(ptr_mic[0] >> 16);
				ptr_ref += this->_referenceChannelsCount;
				ptr_mic += this->_inputChannelsCount;
			}

			//Write to file for delay debug for 1 minute
			if (this->debugEnable)
			{

			}

			/*
			 * VOICEAEC PROCESS
			*/
			status = aec_process(&voice_aec, ref_in[0], mic_in[0], tmp_buf);

			int32_t *ptr_out = (int32_t *)pcleanMicBuffer;
			for (int32_t i = 0; i < framesize_out; i++) {
				ptr_out[i] = (int32_t)(tmp_buf[i] << 16);
			}

			pnChannelMicBuffer += (this->_channel2output + framesize_in * shift);
			delayedRefBuffer += (framesize_in * this->_referenceChannelsCount * this->_sampleSize);
			pcleanMicBuffer += (framesize_out * this->_inputChannelsCount * this->_sampleSize);
		}

		free(tmp_delayedRefBuffer);

		this->_state = VoiceAECSignalProcessorState::opened;
		return 0;
	}

	const std::string& SignalProcessor_VoiceAEC::getJsonConfigurations() const {
		return _jsonConfigDescription;
	}

	int32_t	SignalProcessor_VoiceAEC::getSampleRate() const {
		return this->_sampleRate;
	}

	const char* SignalProcessor_VoiceAEC::getSampleFormat() const {
		return snd_pcm_format_name(this->_sampleFormat);
	}

	int32_t SignalProcessor_VoiceAEC::getPeriodSize() const {
		return this->_periodSize;
	}

	int32_t SignalProcessor_VoiceAEC::getInputChannelsCount() const {
		return this->_inputChannelsCount;
	}

	int32_t SignalProcessor_VoiceAEC::getReferenceChannelsCount() const {
		return this->_referenceChannelsCount;
	}

	uint32_t SignalProcessor_VoiceAEC::getVersionNumber() const {
		return (uint32_t)((uint32_t)1 << 24); //version 1.0.0
	}

	//Private section
	void SignalProcessor_VoiceAEC::setDefaultSettings() {
		this->_sampleRate = SAMPLE_RATE;
		this->_sampleFormat = SND_PCM_FORMAT_S32_LE; //Number should correspond to ALSA formats
		this->_periodSize = PERIOD_SIZE;
		this->_inputChannelsCount = MIC_CHANNELS; //Number of mic channels
		this->_referenceChannelsCount = SPEAKER_CHANNELS; //Number of reference channels (speakers)
		this->_channel2output =	0; //By default use first channel as output
		this->_sampleSize = snd_pcm_format_size(this->_sampleFormat, 1); //Derive sample size from sample format
		this->machine_info = MACHINE_UNKNOWN;
		this->delaySamples = 0;
	}

	// Settings retrieve from Config.in
	void SignalProcessor_VoiceAEC::setConfigSettings() {
	}

	void SignalProcessor_VoiceAEC::initQueue(queue* q, size_t samples_delay, size_t maxSize) {
		q->size = maxSize;
		q->samples = (char*)malloc(q->size);
		q->num_entries = samples_delay * this->_referenceChannelsCount * this->_sampleSize;
		q->head = 0;
		q->tail = samples_delay * this->_referenceChannelsCount * this->_sampleSize;

		//Initialize buffer to zeros
		memset(q->samples, 0, q->size);
	}

	void SignalProcessor_VoiceAEC::queueDestroy(queue* q) {
		free(q->samples);
	}

	void SignalProcessor_VoiceAEC::enqueue(queue* q, const char* samples_ref, size_t sizeBuff) {
		int32_t avail_bytes = q->size - q->tail;
		if ((q->size - q->num_entries) < sizeBuff) {
			std::cout << "enqueue error" << std::endl;
			return;
		}

		if (avail_bytes >= sizeBuff) {
			memcpy(q->samples + q->tail, (char*)samples_ref, sizeBuff);
			q->tail = (q->tail + sizeBuff) % q->size;
			q->num_entries += sizeBuff;
		}
		else {
			memcpy((q->samples) + q->tail, (char*)samples_ref, avail_bytes);
			q->tail = 0;
			int32_t rest_of_samples = sizeBuff - avail_bytes;
			memcpy((q->samples) + q->tail, (char*)samples_ref + avail_bytes, rest_of_samples);
			q->tail = (q->tail + rest_of_samples) % q->size;
			q->num_entries += sizeBuff;
		}
	}

	void SignalProcessor_VoiceAEC::dequeue(queue* q, char * samples, size_t sizeBuff) {

		if (sizeBuff > q->num_entries) {
			memset(samples, 0, sizeBuff);
			std::cout << "dequeue error" << std::endl;
			return;
		}

		if ((q->size - q->head) >= sizeBuff) {
			memcpy(samples, q->samples + q->head, sizeBuff);
			q->head = (q->head + sizeBuff) % q->size;
			q->num_entries -= sizeBuff;
		} else {
			int32_t avail_bytes = (q->size - q->head);
			memcpy(samples, q->samples + q->head, avail_bytes);
			q->head = 0;
			int32_t rest_of_samples = sizeBuff - avail_bytes;
			memcpy(samples + avail_bytes, (q->samples) + q->head, rest_of_samples);
			q->head = rest_of_samples;
			q->num_entries -= sizeBuff;
		}
	}
}

/*
This is a mandatory interface. We need to get an instance of our class, however, we can't
export a Constructor/Destructor. So we create these C functions, which can be dynamically loaded
(their names don't get mangeled, as they are in C, not C++). These return us a pointer to our
instance, which can be used to invoke the rest of functions defined in the implementation.
*/
extern "C"  /* !!!We need to define these functions as extern "C", so their names don't get mangeled and we can load them dynamically!!! */
{
	SignalProcessor::SignalProcessorImplementation* createProcessor() {
        SignalProcessor::SignalProcessor_VoiceAEC* va;
        try {
		    va =  new SignalProcessor::SignalProcessor_VoiceAEC();
        }
        catch (int error) {
            va =  NULL;
        }

        return va;
	}

	void destroyProcessor(SignalProcessor::SignalProcessorImplementation* processorHandle) {
		delete processorHandle;
	}
}
