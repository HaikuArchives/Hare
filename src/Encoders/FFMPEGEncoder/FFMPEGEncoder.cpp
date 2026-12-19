/*
 * Copyright 2000-2026, Hare Team. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#include <Debug.h>
#include <File.h>
#include <FindDirectory.h>
#include <Menu.h>
#include <MenuItem.h>
#include <Message.h>
#include <NodeInfo.h>
#include <Path.h>
#include <Volume.h>

#include <ctype.h>
#include <fs_info.h>
#include <image.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "AudioAttributes.h"
#include "ID3Tags.h"

#include "FFMPEGEncoder.h"

FFMPEGEncoder::FFMPEGEncoder() : AEEncoder(ADDON_NAME) {
	PRINT(("FFMPEGEncoder::FFMPEGEncoder()\n"));

	if (FindExecutable(FFMPEG, ffmpegPath) != B_OK) {
		delete menu;
		menu = 0;
		error = FSS_EXE_NOT_FOUND;
		return;
	}

	if (menu) {
		BMenuItem* item = menu->FindItem(LEVEL_0);
		if (!item) {
			delete menu;
			menu = 0;
		}
	}
}

FFMPEGEncoder::~FFMPEGEncoder() {
	PRINT(("FFMPEGEncoder::~FFMPEGEncoder()\n"));
}

int32
FFMPEGEncoder::Encode(BMessage* message) {
	PRINT(("FFMPEGEncoder::Encode(BMessage*)\n"));

	const char* inputFile;
	const char* outputFile;
	char compressionlevel[4];
	BMessenger messenger;

	//set required fields; quit if not found or error
	if (message->FindString("input file", &inputFile) != B_OK) {
		message->AddString("error", "Error getting input path.\n");
		return B_ERROR;
	}
	if (message->FindString("output file", &outputFile) != B_OK) {
		message->AddString("error", "Error getting output path.\n");
		return B_ERROR;
	}
	if (message->FindMessenger("statusBarMessenger", &messenger) != B_OK) {
		message->AddString("error", "Error getting status bar messenger.\n");
		return B_ERROR;
	}
	if (GetCompressionLevel(compressionlevel) != B_OK) {
		message->AddString("error", "Error getting compression level setting.\n");
		return B_ERROR;
	}

	//check if input file is of correct type
	BFile iFile(inputFile, B_READ_ONLY);
	if (iFile.InitCheck() != B_OK) {
		message->AddString("error", "Error init'ing input file.\n");
		return B_ERROR;
	}
	BNodeInfo info(&iFile);
	if (info.InitCheck() != B_OK) {
		message->AddString("error", "Error getting info on input file.\n");
		return B_ERROR;
	}
	char mime[B_MIME_TYPE_LENGTH];
	if (info.GetType(mime) != B_OK) {
		return FSS_INPUT_NOT_SUPPORTED;
	}
	if ((strcmp(mime, WAV_MIME_TYPE) != 0)
			&& (strcmp(mime, RIFF_WAV_MIME_TYPE) != 0)
			&& (strcmp(mime, RIFF_MIME_TYPE) != 0)) {
		return FSS_INPUT_NOT_SUPPORTED;
	}

	//set up arg list
	int argc = 13;
	const char* argv[argc+1];
	argv[argc] = 0;

	argv[0] = ffmpegPath;
	argv[1] = "-nostdin";
	argv[2] = "-y";
	argv[3] = "-progress";
	argv[4] = "pipe:2";
	argv[5] = "-nostats";
	argv[6] = "-i";
	argv[7] = inputFile;
	argv[8] = "-compression_level";
	argv[9] = compressionlevel;
	argv[10] = "-f";
	argv[11] = "flac";
	argv[12] = outputFile;

#ifdef DEBUG
	{
		int j = 0;
		while (argv[j] != NULL) {
			PRINT(("%s ", argv[j]));
			j++;
		}
		PRINT(("\n"));
	}
#endif

	FILE* out;
	int filedes[2];
	thread_id ffmpeg = CommandIO(filedes, argc, argv);
	if (ffmpeg <= B_ERROR) {
		PRINT(("ERROR: can't load ffmpeg image\n"));
		message->AddString("error", "Error running ffmpeg.\n");
		return B_ERROR;
	}
	out = fdopen(filedes[0], "r");

	resume_thread(ffmpeg);
	close(filedes[1]);

	int32 status = UpdateStatus(out, &messenger);

	close(filedes[0]);

	if (status == FSS_CANCEL_ENCODING) {
		status = send_signal(ffmpeg, SIGTERM);
		PRINT(("status = %d\n", status));
		return FSS_CANCEL_ENCODING;
	}

	status_t err;
	wait_for_thread(ffmpeg, &err);
	if (err != B_OK) {
		PRINT(("Error encoding file: %s\n", inputFile));
		message->AddString("error", "ffmpeg could not encode this file.\n");
		return B_ERROR;
	}

	WriteDetails(message);

	if (CheckForCancel()) {
		PRINT(("Cancel Requested.\n"));
		return FSS_CANCEL_ENCODING;
	}

	return B_OK;
}

const char*
FFMPEGEncoder::GetDefaultPattern() {
	PRINT(("FFMPEGEncoder::LoadDefaultPattern()\n"));

	BPath home;

	if (find_directory(B_USER_DIRECTORY, &home) == B_OK) {
		defaultPattern = home.Path();
		defaultPattern += "/FLAC/%a/%n/%a - %n - %k - %t.flac";
	} else {
		defaultPattern = "/boot/home/FLAC/%a/%n/%a - %n - %k - %t.flac";
	}

	return defaultPattern.String();
}

int32
FFMPEGEncoder::LoadDefaultMenu() {
	PRINT(("FFMPEGEncoder::LoadDefaultMenu()\n"));

	BMenu* compressionMenu;
	BMenuItem* item;

	menu = new BMenu(name.String());

	//Compression Menu
	compressionMenu = new BMenu(COMPRESSION_STR);
	compressionMenu->SetRadioMode(true);
	item = new BMenuItem(LEVEL_0, NULL);
	compressionMenu->AddItem(item);
	item = new BMenuItem(LEVEL_1, NULL);
	compressionMenu->AddItem(item);
	item = new BMenuItem(LEVEL_2, NULL);
	compressionMenu->AddItem(item);
	item = new BMenuItem(LEVEL_3, NULL);
	compressionMenu->AddItem(item);
	item = new BMenuItem(LEVEL_4, NULL);
	compressionMenu->AddItem(item);
	item = new BMenuItem(LEVEL_5, NULL);
	item->SetMarked(true);
	compressionMenu->AddItem(item);
	item = new BMenuItem(LEVEL_6, NULL);
	compressionMenu->AddItem(item);
	item = new BMenuItem(LEVEL_7, NULL);
	compressionMenu->AddItem(item);
	item = new BMenuItem(LEVEL_8, NULL);
	compressionMenu->AddItem(item);
	item = new BMenuItem(LEVEL_9, NULL);
	compressionMenu->AddItem(item);
	item = new BMenuItem(LEVEL_10, NULL);
	compressionMenu->AddItem(item);
	item = new BMenuItem(LEVEL_11, NULL);
	compressionMenu->AddItem(item);
	item = new BMenuItem(LEVEL_12, NULL);
	compressionMenu->AddItem(item);
	menu->AddItem(compressionMenu);

	return B_OK;
}

int32
FFMPEGEncoder::GetCompressionLevel(char* compressionlevel) {
	PRINT(("FFMPEGEncoder::GetCompressionLevel(char*)\n"));

	BMenuItem* item;
	BMenu* compressionMenu;

	item = menu->FindItem(COMPRESSION_STR);
	if (!item) {
		return B_ERROR;
	}
	compressionMenu = item->Submenu();
	if (!compressionMenu) {
		return B_ERROR;
	}

	item = compressionMenu->FindMarked();
	if (!item) {
		return B_ERROR;
	}

	const char* label = item->Label();
	strcpy(compressionlevel, "99");
	if (strcmp(label, LEVEL_0) == 0) {
		strcpy(compressionlevel, "0");
	} else if (strcmp(label, LEVEL_1) == 0) {
		strcpy(compressionlevel, "1");
	} else if (strcmp(label, LEVEL_2) == 0) {
		strcpy(compressionlevel, "2");
	} else if (strcmp(label, LEVEL_3) == 0) {
		strcpy(compressionlevel, "3");
	} else if (strcmp(label, LEVEL_4) == 0) {
		strcpy(compressionlevel, "4");
	} else if (strcmp(label, LEVEL_5) == 0) {
		strcpy(compressionlevel, "5");
	} else if (strcmp(label, LEVEL_6) == 0) {
		strcpy(compressionlevel, "6");
	} else if (strcmp(label, LEVEL_7) == 0) {
		strcpy(compressionlevel, "7");
	} else if (strcmp(label, LEVEL_8) == 0) {
		strcpy(compressionlevel, "8");
	} else if (strcmp(label, LEVEL_9) == 0) {
		strcpy(compressionlevel, "9");
	} else if (strcmp(label, LEVEL_10) == 0) {
		strcpy(compressionlevel, "10");
	} else if (strcmp(label, LEVEL_11) == 0) {
		strcpy(compressionlevel, "11");
	} else if (strcmp(label, LEVEL_12) == 0) {
		strcpy(compressionlevel, "12");
	}
	if (strcmp(compressionlevel, "99") == 0) {
		return B_ERROR;
	}
	return B_OK;
}

int32
FFMPEGEncoder::UpdateStatus(FILE* out, BMessenger* messenger) {
	PRINT(("FFMPEGEncoder::UpdateStatus(FILE*,BMessenger*)\n"));

	float prev = 0.0;
	float curr = 0.0;
	char linebuffer[2048];
	double totalseconds = 0;
	int64 microseconds = 0;
	int hours = 0;
	int minutes = 0;
	double seconds = 0.0;

	while (1) {
		if (CheckForCancel()) {
			PRINT(("Cancel Requested.\n"));
			return FSS_CANCEL_ENCODING;
		}

		if (fgets(linebuffer, 2048, out) == NULL) {
			PRINT(("EOF or read error.\n"));
			return B_ERROR;
		}

		if ((strncmp(linebuffer, "  Duration:", 11) == 0) && (totalseconds == 0)) {
			int parsed = sscanf(&linebuffer[12], "%d:%d:%lf", &hours, &minutes, &seconds);
			if (parsed == 3) {
				totalseconds = hours * 3600 + minutes * 60 + seconds;
			}
		}

		if (strncmp(linebuffer, "out_time_us=", 12) == 0) {
			if (isdigit(linebuffer[12])) {
				microseconds = strtoll(&linebuffer[12], NULL, 10);
				if ((totalseconds > 0) && (microseconds > 0)) {
					curr = (microseconds / 1000000.0 / totalseconds) * 100;
				}
			}
			if (curr > 100) {
				curr = 100;
			}

			if (curr > prev) {
				BMessage updateMsg(B_UPDATE_STATUS_BAR);
				updateMsg.AddFloat("delta", curr - prev);
				messenger->SendMessage(&updateMsg);
				prev = curr;
			}
		}

		if (strncmp(linebuffer, "progress=end", 12) == 0) {
			if (prev < 100) {
				BMessage updateMsg(B_UPDATE_STATUS_BAR);
				updateMsg.AddFloat("delta", 100 - prev);
				messenger->SendMessage(&updateMsg);
			}
			break;
		}
	}
	PRINT(("DONE ENCODING\n"));
	return B_OK;
}

int32
FFMPEGEncoder::WriteDetails(BMessage* message) {
	PRINT(("FFMPEGEncoder::WriteDetails(BMessage*)\n"));

	int32 status = B_OK;

	const char* outputFile;
	const char* artist = NULL;
	const char* album = NULL;
	const char* title = NULL;
	const char* year = NULL;
	const char* comment = NULL;
	const char* track = NULL;
	const char* genre = NULL;

	if (message->FindString("output file", &outputFile) != B_OK) {
		return B_ERROR;
	}

	message->FindString("artist", &artist);
	message->FindString("album", &album);
	message->FindString("title", &title);
	message->FindString("year", &year);
	message->FindString("comment", &comment);
	message->FindString("track", &track);
	message->FindString("genre", &genre);

	dev_t device = dev_for_path(outputFile);
	BVolume volume(device);
	if (volume.InitCheck() != B_OK) {
		return B_ERROR;
	}

	BFile flacFile(outputFile, B_READ_WRITE);
	if (flacFile.InitCheck() != B_OK) {
		return B_ERROR;
	}

	if (volume.KnowsMime()) {
		BNodeInfo info(&flacFile);
		if (info.InitCheck() != B_OK) {
			return B_ERROR;
		}
		if (info.SetType(FLAC_MIME_TYPE) != B_OK) {
			status = B_ERROR;
		}
	}

	if (volume.KnowsAttr()) {
		AudioAttributes attributes(&flacFile);
		attributes.SetArtist(artist);
		attributes.SetAlbum(album);
		attributes.SetTitle(title);
		attributes.SetYear(year);
		attributes.SetComment(comment);
		attributes.SetTrack(track);
		attributes.SetGenre(genre);
		if (attributes.Write() != B_OK) {
			status = B_ERROR;
		}
	}

	ID3Tags tags(outputFile);
	tags.SetArtist(artist);
	tags.SetAlbum(album);
	tags.SetTitle(title);
	tags.SetYear(year);
	tags.SetComment(comment);
	tags.SetTrack(track);
	tags.SetGenre(genre);
	if (tags.Write() != B_OK) {
		status = B_ERROR;
	}

	return status;
}

thread_id
FFMPEGEncoder::CommandIO(int* filedes, int argc, const char** argv) {
	PRINT(("FFMPEGEncoder::CommandIO(int*,int,const char**)\n"));

	int oldstderr;

	pipe(filedes);
	oldstderr = dup(STDERR_FILENO);
	close(STDERR_FILENO);
	dup2(filedes[1], STDERR_FILENO);

	thread_id ret = load_image(argc, argv, (const char**)environ);

	dup2(oldstderr, STDERR_FILENO);
	close(oldstderr);

	return ret;
}

//function called by Flipside A.E. to get new AEEncoder subclass
AEEncoder*
load_encoder() {
	return new FFMPEGEncoder();
}
