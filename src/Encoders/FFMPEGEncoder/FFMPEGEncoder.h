/*
 * Copyright 2000-2026, Hare Team. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef __FFMPEGENCODER_H__
#define __FFMPEGENCODER_H__

#include <stdio.h>

#include "AEEncoder.h"

#define ADDON_NAME "FFMPEG FLAC"

#define COMPRESSION_STR "Compression Level"
#define LEVEL_0  " 0 (fastest)                         "
#define LEVEL_1  " 1                                   "
#define LEVEL_2  " 2                                   "
#define LEVEL_3  " 3                                   "
#define LEVEL_4  " 4                                   "
#define LEVEL_5  " 5 (default)                         "
#define LEVEL_6  " 6                                   "
#define LEVEL_7  " 7                                   "
#define LEVEL_8  " 8                                   "
#define LEVEL_9  " 9                                   "
#define LEVEL_10 " 10                                  "
#define LEVEL_11 " 11                                  "
#define LEVEL_12 " 12 (smallest)                       "

#define FLAC_MIME_TYPE "audio/x-flac"
#define WAV_MIME_TYPE "audio/wav"
#define RIFF_WAV_MIME_TYPE "audio/x-wav"
#define RIFF_MIME_TYPE "audio/x-riff"

#define FFMPEG "ffmpeg"

class BMessage;
class BMessenger;

class FFMPEGEncoder : public AEEncoder {
public:
	FFMPEGEncoder();
	~FFMPEGEncoder();

	virtual int32 Encode(BMessage* encodeMessage);
	virtual const char* GetDefaultPattern();

protected:
	virtual int32 LoadDefaultMenu();

private:
	char ffmpegPath[B_PATH_NAME_LENGTH+1];

	int32 GetCompressionLevel(char* compressionlevel);
	int32 UpdateStatus(FILE* out, BMessenger* messenger);
	int32 WriteDetails(BMessage* encodeMessage);
	thread_id CommandIO(int* filedes, int argc, const char** argv);
};

extern char** environ;

#endif
