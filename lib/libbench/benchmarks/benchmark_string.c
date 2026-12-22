#include <u.h>
#include <libc.h>
#include <bench.h>

/* the numbers 1 to 1024, much longer than the copies */
static char teststring[4096];

void
benchstrncpy32(B *b)
{
	int i;
	char buf[33];

	for(i = 0; i < b->N; i++)
		strncpy(buf, teststring, 32);

	benchbytes(b, 32);
}

void
benchsnprint32(B *b)
{
	int i;
	char buf[33];

	for(i = 0; i < b->N; i++)
		snprint(buf, sizeof(buf), "%s", teststring);

	benchbytes(b, 32);
}

BItem tests[] = {
	{"strncpy32", benchstrncpy32},
	{"snprint32", benchsnprint32},
};

void
main(int argc, char *argv[])
{
	int i;
	char *p;

	ARGBEGIN{
	}ARGEND

	p = teststring;
	for(i = 1; i <= 1024; i++)
		p = seprint(p, teststring+sizeof(teststring), "%d", i);

	benchinit();

	for(i = 0; i < nelem(tests); i++){
		if(argv[0] == nil || strncmp(argv[0], tests[i].name, strlen(argv[0])) == 0)
			bench(tests[i].name, tests[i].fn);
	}

	exits(nil);
}
