#include <u.h>
#include <libc.h>
#include <thread.h>

#include "hashmap.h"

#define NELEMENTS 1024

int mainstacksize = 256 * 1024;

void
test_hashmap_put_get(void)
{
	Hashmap *h;
	int i;
	void *value;

	struct {
		void *key, *value;
	} tt[NELEMENTS];

	for(i = 0; i < nelem(tt); i++){
		tt[i].key = (void*)i;
		tt[i].value = (void*)i;
	}

	assert(hashmap_ensure_allocated(&h, nil) >= 0);

	for(i = 0; i < nelem(tt); i++){
		assert(hashmap_put(h, tt[i].key, tt[i].value) >= 0);
	}

	for(i = 0; i < nelem(tt); i++){
		assert(hashmap_get(h, tt[i].key) == tt[i].value);
	}

	for(i = 0; i < nelem(tt); i++){
		assert(hashmap_delete(h, tt[i].key, &value) >= 0);
		assert(value == tt[i].value);
		assert(hashmap_get(h, tt[i].key) == nil);
	}
}

void
test_hashmap_delete(void)
{
	Hashmap *h;
	const void *key = (void*)0x1234, *value = (void*)0x5678;
	void *ovalue;

	assert(hashmap_ensure_allocated(&h, nil) >= 0);

	assert(hashmap_put(h, key, value) >= 0);
	assert(hashmap_get(h, key) == value);
	assert(hashmap_delete(h, key, &ovalue) >= 0);
	assert(ovalue == value);
	assert(hashmap_get(h, key) == nil);
}

void
threadmain(int argc, char *argv[])
{
	ARGBEGIN{
	}ARGEND

	test_hashmap_put_get();
	test_hashmap_delete();

	exits(nil);
}
