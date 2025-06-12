# Copyright 2025 NXP

CFLAGS +=
CPLUS_FLAGS =

all: echo_cancellation_test

BUILD_DIR = ./build/

AEC_TEST_SRCS := \
		aec_test.cc \
		wave_func.cc

AEC_TEST_HDRS := \
		wave_func.h \
		aec_wrap.h

echo_cancellation_test_LOCAL_SRCS := $(AEC_TEST_SRCS)
echo_cancellation_test_LOCAL_HDRS := $(AEC_TEST_HDRS)
echo_cancellation_test_LOCAL_OBJS := $(addprefix $(CORE_OBJDIR), $(patsubst %.S,%.o,$(patsubst %.cc,%.o,$(patsubst %.c,%.o,$(echo_cancellation_test_LOCAL_SRCS)))))

LIST = $(addprefix $(BUILD_DIR)/, $(echo_cancellation_test_LOCAL_OBJS))

INCLUDES := -I../include
LIBRARY := ../aec_lib/build/lib_tflite_voice_aec.so

echo_cancellation_test_BINARY := $(BINDIR)echo_cancellation_test
$(echo_cancellation_test_BINARY) : $(BUILD_DIR) $(echo_cancellation_test_LOCAL_OBJS) $(LIBRARY)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(INCLUDES) \
	-o $(BUILD_DIR)$(echo_cancellation_test_BINARY) $(LIST) \
	$(LIBRARY) $(LDFLAGS) -ltensorflow-lite
echo_cancellation_test: $(echo_cancellation_test_BINARY)

$(BUILD_DIR):
	@mkdir -p $@

%.o: %.cc
	$(CXX) $(CPPFLAGS) $(INCLUDES) -fPIC -c -o $(BUILD_DIR)/$@ $<

%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDES) -fPIC -c -o $(BUILD_DIR)/$@ $<

clean:
	rm -rf $(BUILD_DIR)
