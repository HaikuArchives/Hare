#ifndef __CDCACHECOPY_H__
#define __CDCACHECOPY_H__

#include <Path.h>


class CDCacheCopy {
public:
	CDCacheCopy(const char* infile);
	~CDCacheCopy();
	void Copy();
	static status_t ClearCacheDirectory();
	status_t InitCheck() const { return status; }
	const char* getpath() const { return pathtowavefile.Path(); }
private:
	BPath pathtowavefile;
	BPath infilePath;
	BPath targetFile;
	char mimeType[B_MIME_TYPE_LENGTH];
	bool copycreated;
	bool needscopy;
	status_t status;
};

#endif
