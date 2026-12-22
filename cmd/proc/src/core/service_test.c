#include <u.h>
#include <libc.h>
#include <thread.h>

#include "fragment.h"

#include "forward.h"
#include "manager.h"
#include "unit.h"
#include "service.h"

int mainstacksize = 128 * 1024;

static Manager *manager;
static Channel *waitchan;

void
test_service_init_load_start_stop(void)
{
	int r;
	Unit *u;
	Service *s;

	Waitmsg *msg;

	r = manager_load_unit(manager, "test.service", &u);
	assert(r >= 0);

	s = (Service*)u;

	assert(UNIT_VTABLE(s)->start(s) >= 0);

	sleep(500);

	msg = recvp(waitchan);
	assert(msg != nil);
	assert(msg->pid == s->pid);

	assert(UNIT_VTABLE(u)->stop(u) >= 0);
	free(u);
}

void
threadmain(int argc, char *argv[])
{
	ARGBEGIN{
	}ARGEND

	assert(manager_new(&manager) >= 0);

	waitchan = threadwaitchan();

	test_service_init_load_start_stop();

	exits(nil);
}
