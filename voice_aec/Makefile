VERSION = 1.0

BUILD_DIR = ./build/

CPPFLAGS += -O3 -Wno-format-security
LIBRARY =
INCLUDES = $(addprefix -I, ./ ../include)

SRCS =	./SignalProcessor_VoiceAEC.cpp \
	../aec_lib/aec_wrap.cc \
	../aec_model_model_data.cc

vpath %.cpp $(dir $(SRCS))
vpath %.cc $(dir $(SRCS))
vpath %.c $(dir $(SRCS))

OBJ =	$(addsuffix .o, $(notdir  $(basename $(SRCS))))
LIST = $(addprefix $(BUILD_DIR)/, $(OBJ))

PROGRAM  := libvoiceaec

all: VOICE_AEC

VOICE_AEC : $(BUILD_DIR) $(OBJ)
	$(CXX) -o $(BUILD_DIR)/$(PROGRAM).so.$(VERSION) -shared $(LIST) $(LIBRARY) $(LDFLAGS) -Wl,-soname,$(PROGRAM).so.$(VERSION) -ltensorflow-lite

$(BUILD_DIR):
	@mkdir -p $@

%.o: %.cpp
	$(CXX) $(CPPFLAGS) $(INCLUDES) ${MACROS} -fPIC -c -o $(BUILD_DIR)/$@ $<

%.o: %.cc
	$(CXX) $(CPPFLAGS) $(INCLUDES) ${MACROS} -fPIC -c -o $(BUILD_DIR)/$@ $<

%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDES) -fPIC -c -o $(BUILD_DIR)/$@ $<

clean:
	@rm -rf $(BUILD_DIR)
	@echo "Removed '$(BUILD_DIR)' directory"

distclean:
	@rm -rf build
	@echo "Removed 'build' directory"
