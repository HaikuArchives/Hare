#include "CDCacheCopy.h"
#include "AEEncoder.h"
#include "AppDefs.h"

#include <Directory.h>
#include <Entry.h>
#include <Errors.h>
#include <FindDirectory.h>
#include <List.h>
#include <Message.h>
#include <Messenger.h>
#include <Mime.h>
#include <Node.h>
#include <NodeInfo.h>
#include <Path.h>
#include <Roster.h>
#include <SupportDefs.h>
#include <Volume.h>

#include <fcntl.h>
#include <fs_info.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static bool
CheckFreeSpace(const char* path, off_t bytesneeded)
{
	dev_t device = dev_for_path(path);
	if (device < 0)
		return false;
	BVolume volume(device);
	if (volume.InitCheck() != B_OK)
		return false;
	off_t freeBytes = volume.FreeBytes();
	return (freeBytes > bytesneeded);
}


static bool
GetMimeType(const char* path, char* mimetype) {
	BNode node(path);
	if (node.InitCheck() != B_OK) {
		return false;
	}
	BNodeInfo nodeInfo(&node);
	if (nodeInfo.InitCheck() != B_OK) {
		return false;
	}
	if (nodeInfo.GetType(mimetype) != B_OK) {
		update_mime_info(path, false, true, false);
		if (nodeInfo.GetType(mimetype) != B_OK) {
			return false;
		}
	}
	return true;
}


static bool
SetMimeType(const char* path, const char* mimetype) {
	BNode node(path);
	status_t status = node.InitCheck();
	if (status != B_OK)
		return false;

	BNodeInfo nodeInfo(&node);
	status = nodeInfo.InitCheck();
	if (status != B_OK)
		return false;

	status = nodeInfo.SetType(mimetype);
	if (status == B_OK) {
		return true;
	}
	return false;
}


static bool
IsOnCDDAVolume(const BPath& path) {
	if (path.InitCheck() != B_OK)
		return false;
	dev_t device = dev_for_path(path.Path());
	if (device < 0)
		return false;
	fs_info info;
	if (fs_stat_dev(device, &info) != B_OK)
		return false;
	return strcmp(info.fsh_name, "cdda") == 0;
}


static bool
IsExistingDir(const BPath& path)
{
	BEntry entry(path.Path(), true);
	if (entry.InitCheck() != B_OK || !entry.Exists())
		return false;
	return entry.IsDirectory();
}


static status_t
DeleteFile(const BPath& path) {
	BEntry entry(path.Path());
	if (!entry.Exists())
		return B_ENTRY_NOT_FOUND;
	status_t status = entry.Remove();
	if (status != B_OK) {
		fprintf(stderr, "Failed to delete %s: %s\n", path.Path(), strerror(status));
	}
	return status;
}


static int
InstancesRunning(const char* signature) {
	BList teamList;
	be_roster->GetAppList(signature, &teamList);
	return teamList.CountItems();
}


status_t
CDCacheCopy::ClearCacheDirectory() {
	BPath hareCacheDir;
	BPath filetodelete;
	if (find_directory(B_USER_CACHE_DIRECTORY, &hareCacheDir) == B_OK) {
		hareCacheDir.Append("Hare");
		// Only delete left over cache files if this is the only instance running
		if (InstancesRunning(SIGNATURE) == 1) {
			BDirectory dir(hareCacheDir.Path());
			status_t status = dir.InitCheck();
			if (status != B_OK) {
				return status;
			}
			BEntry entry;
			while (dir.GetNextEntry(&entry) == B_OK) {
				// Skip subdirectories; remove only files and symlinks
				if (!entry.IsDirectory()) {
					if (entry.GetPath(&filetodelete) == B_OK) {
						DeleteFile(filetodelete);
					}
				}
			}
		}
	}
	return B_OK;
}


void
CDCacheCopy::Copy(BMessenger statusBarMessenger) {
	ssize_t size;
	ssize_t bytesWritten = 0;
	off_t totalBytesWritten = 0;
	ssize_t prev = 0;
	ssize_t curr = 0;
	const size_t kBufferSize = 4 * 65536;

	if (!needscopy) {
		return;
	}

	int wavsource = open(CDCacheCopy::infilePath.Path(), O_RDONLY, 0);
	if (wavsource < 0) {
		CDCacheCopy::status = B_ERROR;
		return;
	}

	int wavtarget = open(targetFile.Path(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (wavtarget < 0) {
		close(wavsource);
		CDCacheCopy::status = B_ERROR;
		return;
	}
	uint8* buffer = new uint8[kBufferSize];
	while ((size = read(wavsource, buffer, kBufferSize)) > 0) {
		thread_id cachecopy = find_thread("_Encoder_");
		if (has_data(cachecopy)) {
			thread_id sender;
			int32 code = receive_data(&sender, 0, 0);
			if (code == FSS_CANCEL_ENCODING) {
				CDCacheCopy::status = B_CANCELED;
				break;
			}
		}

		bytesWritten = write(wavtarget, buffer, size);
		if (bytesWritten < 0) {
			CDCacheCopy::status = B_IO_ERROR;
			break;
		}
		totalBytesWritten += bytesWritten;
		if (bytesWritten > 0) {
			BMessage updateMsg(B_UPDATE_STATUS_BAR);
			if (CDCacheCopy::tracksize != 0) {
				curr = (totalBytesWritten * 100) / (CDCacheCopy::tracksize);
			}
			if (curr != prev) {
				updateMsg.AddFloat("delta", (curr - prev));
				statusBarMessenger.SendMessage(&updateMsg);
			}
		}
		if (bytesWritten < size) {
			CDCacheCopy::status = B_IO_ERROR;
			break;
		}
		prev = curr;
	}
	close(wavsource);
	close(wavtarget);
	if ((CDCacheCopy::status == B_CANCELED) ||
			(bytesWritten < size) || (size < 0)) {
		DeleteFile(targetFile.Path());
	} else {
		if (!SetMimeType(targetFile.Path(),mimeType)) {
			DeleteFile(targetFile.Path());
		} else {
			CDCacheCopy::pathtowavefile = targetFile.Path();
			CDCacheCopy::copycreated = true;
			CDCacheCopy::status = B_OK;
		}
	}
	delete[] buffer;
}


CDCacheCopy::CDCacheCopy(const char* inputfile) {
	CDCacheCopy::copycreated = false;
	needscopy = false;
	CDCacheCopy::status = B_ERROR;
	CDCacheCopy::infilePath.SetTo(inputfile);

	if (!IsOnCDDAVolume(CDCacheCopy::infilePath)) {
		CDCacheCopy::pathtowavefile = CDCacheCopy::infilePath;
		CDCacheCopy::status = B_OK;
		return;
	}

	if (find_directory(B_USER_CACHE_DIRECTORY, &targetFile) != B_OK) {
		return;
	}

	targetFile.Append("Hare");
	if (!IsExistingDir(targetFile.Path())) {
		create_directory(targetFile.Path(), 0755);
	}

	BNode node(inputfile);
	if (node.GetSize(&tracksize) != B_OK) {
		return;
	}
	if (!CheckFreeSpace(targetFile.Path(), tracksize)) {
		CDCacheCopy::status = B_DEVICE_FULL;
		return;
	}
	targetFile.Append(infilePath.Leaf());
	if (!GetMimeType(inputfile, mimeType)) {
		return;
	}
	needscopy = true;
}


CDCacheCopy::~CDCacheCopy() {
	if (copycreated) {
		DeleteFile(CDCacheCopy::pathtowavefile);
	}
}
