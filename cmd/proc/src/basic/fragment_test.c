#include <u.h>
#include <libc.h>
#include <thread.h>

#include "fragment.h"

int mainstacksize = 256 * 1024;

void
test_fragment_get_key(void)
{
	int r;
	char *v;
	Fragment *frag;

	r = fragment_open("test.service", &frag);
	assert(r >= 0);

	v = fragment_get_key(frag, "service", "execstart");
	assert(v);
	
	r = strcmp(v, "/bin/sleep 1");
	assert(r == 0);

	fragment_close(frag);
}

void
test_fragment_mtime(void)
{
	int r;
	Fragment *frag;

	r = fragment_open("test.service", &frag);
	assert(r >= 0);

	assert(fragment_mtime(frag) > 0);

	fragment_close(frag);
}

void
threadmain(int argc, char *argv[])
{
	ARGBEGIN{
	}ARGEND

	test_fragment_get_key();

	exits(nil);
}
