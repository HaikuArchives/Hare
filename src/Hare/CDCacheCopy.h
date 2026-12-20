#ifndef __CDCACHECOPY_H__
#define __CDCACHECOPY_H__

#include <Path.h>


class CDCacheCopy {
public:
	CDCacheCopy(const char* infile);
	~CDCacheCopy();
	static status_t ClearCacheDirectory();
	status_t InitCheck() const { return status; }
	const char* getpath() const { return pathtowavefile.Path(); }
private:
	BPath pathtowavefile;
	bool copycreated;
	status_t status;
};

#endif
