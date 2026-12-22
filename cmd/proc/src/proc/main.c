#include <u.h>
#include <libc.h>
#include <thread.h>

#include "log.h"

#include "forward.h"
#include "unit.h"
#include "manager.h"

/* fat stacks */
int mainstacksize = 128 * 1024;

static Manager *manager;
static char *servicedir = ".";

static int
catcher(void *ureg, char *msg)
{
	USED(ureg);

	if(strstr(msg, "alarm") != nil)
		return 1;

	return 0;
}

void
usage(void)
{
	fprint(2, "usage: %s [-d] [-s servicedir]\n", argv0);
	threadexitsall(nil);
}

void
threadmain(int argc, char *argv[])
{
	int r;

	quotefmtinstall();

	ARGBEGIN{
	case 'd':
		log_level_set(LOG_DEBUG);
		break;
	case 's':
		servicedir = EARGF(usage());
		break;
	default:
		usage();
	}ARGEND

	threadnotify(catcher, 1);

	r = manager_new(&manager);
	if(r < 0)
		sysfatal("Manager allocation failed: %r");

	r = manager_setup(manager, servicedir);
	if(r < 0)
		sysfatal("Manager setup failed: %r");

	r = manager_run(manager);
	if(r < 0)
		sysfatal("Manager run failed: %r");

	threadexitsall(nil);
}
