#include <u.h>
#include <libc.h>
#include <bio.h>
#include <ndb.h>

#include "fragment.h"

struct Fragment {
	Ndb *db;
};

int
fragment_open(const char *path, Fragment **frag)
{
	Ndb *ndb;
	Fragment *f;

	assert(path);
	assert(frag);

	ndb = ndbopen(path);
	if(ndb == nil)
		return -1;

	f = mallocz(sizeof(Fragment), 1);
	if(f == nil){
		ndbclose(ndb);
		return -1;
	}

	f->db = ndb;
	*frag = f;

	return 0;
}

void
fragment_close(Fragment *frag)
{
	assert(frag);

	ndbclose(frag->db);
	free(frag);
}

char*
fragment_get_key(Fragment *frag, const char *section, const char *key)
{
	char *v;

	assert(frag);
	assert(section);
	assert(key);

	v = ndbgetvalue(frag->db, nil, section, "", key, nil);
	return v;
}

ulong
fragment_mtime(Fragment *frag)
{
	assert(frag);

	return frag->db->mtime;
}
