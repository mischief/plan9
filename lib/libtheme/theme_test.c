#include <u.h>
#include <libc.h>
#include <draw.h>

#include "theme.h"

static void
test_themeget(void)
{
	ulong r;

	themeinit("test");

	/* will fall back to theme=default */
	r = themeget("foreground", DNotacolor);
	assert(r == 0x808080ff);
	r = themeget("background", DNotacolor);
	assert(r == 0x262626ff);
	r = themeget("notexist", DNotacolor);
	assert(r == DNotacolor);

	themeend();
}

void
main(int argc, char *argv[])
{
	char wd[256];

	ARGBEGIN{
	}ARGEND

	putenv("home", getwd(wd, sizeof(wd)));

	test_themeget();

	exits(nil);
}
