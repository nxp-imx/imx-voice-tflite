# Copyright 2025 NXP

CFLAGS += -DNDEBUG -Wno-format-security
VERSION = 1.0

CPLUS_FLAGS =

INSTALLDIR := ./release

BUILD_ARCH ?= CortexA53
export BUILD_ARCH

all: AEC_LIB AEC_TEST VOICE_AEC

AEC_LIB: | $(INSTALLDIR)
	@echo "--- Build aec_Lib library ---"
	make -C ./aec_lib/

AEC_TEST: | $(INSTALLDIR)
	@echo "--- Build aec_test library ---"
	make -C ./aec_lib/
	make -C ./aec_test/

VOICE_AEC: | $(INSTALLDIR)
	@echo "--- Build voice_aec library ---"
	make -C ./voice_aec/
	cp ./voice_aec/build/libvoiceaec.so.$(VERSION) $(INSTALLDIR)/

$(INSTALLDIR) :
	mkdir $@

clean:
	rm -rf ./release
	make -C ./aec_lib clean
	make -C ./aec_test clean
	make -C ./voice_aec clean

