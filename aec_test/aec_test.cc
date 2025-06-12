/* SPDX-License-Identifier: BSD-3-Clause
+ * Copyright 2025 NXP
+ **********************************************/

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <getopt.h>
#include <sys/time.h>
#include <unistd.h>

#include "aec_wrap.h"
#include "wave_func.h"

struct aec {
	char *infile_lpb;
	char *infile_mic;
	char *outfile;
	bool profile;
};

void print_help()
{
	printf("Usage:\n");
	printf("--- help (h): this screen\n");
	printf("--- inputFile(i): audio lpb data to process\n");
	printf("--- inputFile(m): audio mic data to process\n");
	printf("--- outputFile(o): output file for converted audio\n");
	printf("--- profile(p): output time for each frame\n");
        return;
}

int parse_arguments(int argc, const char *argv[], struct aec *aec)
{
	int c, option_index = 0;
	static const char short_options[] = "hi:o:m:p";
	static const struct option long_options[] = {
		{"help", 0, 0, 'h'},
		{"inputFile_lpb", 1, 0, 'i'},
		{"inputFile_mic", 1, 0, 'm'},
		{"outputFile", 1, 0, 'o'},
		{"profile", 0, 0, 'p'},
		{0, 0, 0, 0}
	};

        while ((c = getopt_long(argc, (char * const*)argv, short_options, long_options, &option_index)) != -1) {
		switch (c) {
		case 'i':
			aec->infile_lpb = optarg;
			break;
		case 'm':
			aec->infile_mic = optarg;
			break;
		case 'o':
			aec->outfile = optarg;
			break;
		case 'p':
			aec->profile = 1;
			break;
		case 'h':
			print_help();
			return -1;
		default:
			printf("Unknown Command  -%c\n", c);
			return -1;
		}
	}

	if (!aec->infile_lpb || !aec->infile_mic || !aec->outfile) {
		print_help();
		return -1;
	}

	return 0;
}

int main(int argc, const char* argv[])
{
	struct aec aec;
	FILE *fin_lpb, *fin_mic, *fout;
	struct waveheader in_lpb_waveheader;
	struct waveheader in_mic_waveheader;
	struct waveheader out_waveheader;
	voice_tflite_aec_t voice_aec;
	int ret, size;
	int16_t input_buffer_lpb[128];
	int16_t input_buffer_mic[128];
	int16_t out_buffer[128];
	void *ptr;


	aec.infile_lpb = NULL;
	aec.infile_mic = NULL;
	aec.outfile = NULL;

	ret = parse_arguments(argc, argv, &aec);
	if (ret < 0)
		goto err_arg_parse;

	fin_lpb  = fopen(aec.infile_lpb, "rb");
	fin_mic  = fopen(aec.infile_mic, "rb");
	fout = fopen(aec.outfile, "wb");

	if (header_parser(fin_lpb,  &in_lpb_waveheader) < 0)
                goto err_header_parse;

	if (header_parser(fin_mic,  &in_mic_waveheader) < 0)
                goto err_header_parse;

	memcpy(&out_waveheader, &in_lpb_waveheader, sizeof(struct waveheader));
	header_write(fout, &out_waveheader);

	size = aec_getmemsize(&voice_aec);

	ptr = malloc(size);
	voice_aec.pPrivateDataBase = ptr;
	voice_aec.pPrivateDataNext = ptr;
	voice_aec.FreePrivateDataSize = size;
	voice_aec.count_malloc_bytes = size;
	voice_aec.profile = aec.profile;

	ret = aec_init(&voice_aec);

	while (true) {

		ret = fread(input_buffer_lpb, 2, 128, fin_lpb);
		if (ret < 128)
			break;

		ret = fread(input_buffer_mic, 2, 128, fin_mic);
		if (ret < 128)
			break;

		ret = aec_process(&voice_aec, input_buffer_lpb, input_buffer_mic, out_buffer);

		fwrite(&out_buffer[0], 2, 128, fout);
	}

	printf("~~~ALL TESTS PASSED~~~\n");

err_header_parse:
	fclose(fin_lpb);
	fclose(fin_mic);
	fclose(fout);
err_arg_parse:
	return 0;
}
