# Copyright 2025 NXP

CFLAGS +=
CPLUS_FLAGS =

BUILD_DIR = ./build/

AEC_TEST_SRCS := \
		aec_test.cc \
		wave_func.cc

AEC_TEST_HDRS := \
		wave_func.h \
		aec_wrap.h

AEC_WRAP_SRCS := \
		aec_wrap.cc \
		aec_model_model_data.cc

AEC_WRAP_HDRS := \
		aec_wrap.h \
		aec_model_model_data.h

INCLUDES := -I../include
echo_cancellation_lib_LOCAL_SRCS := $(AEC_WRAP_SRCS)
echo_cancellation_lib_LOCAL_HDRS := $(AEC_WRAP_HDRS)
echo_cancellation_lib_LOCAL_OBJS := $(addprefix $(CORE_OBJDIR), $(patsubst %.S,%.o,$(patsubst %.cc,%.o,$(patsubst %.c,%.o,$(echo_cancellation_lib_LOCAL_SRCS)))))
LIST = $(addprefix $(BUILD_DIR)/, $(echo_cancellation_lib_LOCAL_OBJS))

echo_cancellation_LIB := $(LIBDIR)lib_tflite_voice_aec.so
$(echo_cancellation_LIB) : $(BUILD_DIR) $(echo_cancellation_lib_LOCAL_OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(LDFLAGS) -o $(BUILD_DIR)/$(echo_cancellation_LIB) $(LIST) -shared -ltensorflow-lite

$(BUILD_DIR):
	@mkdir -p $@

%.o: %.cc
	$(CXX) $(CPPFLAGS) $(INCLUDES) ${MACROS} -fPIC -c -o $(BUILD_DIR)/$@ $<

%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDES) -fPIC -c -o $(BUILD_DIR)/$@ $<

clean:
	rm -rf $(BUILD_DIR)
