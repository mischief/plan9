#include <u.h>
#include <libc.h>
#include <thread.h>

#include "girzu.h"

#define DBG if(1)

extern int cas(long *p, long ov, long nv);

void
wginit(WaitGroup *wg, long count)
{
	DBG fprint(2, "wginit %#p %ld\n", wg, count);

	memset(wg, 0, sizeof(*wg));
	wg->l = &wg->QLock;
	if(cas(&wg->ref, 0, count) == 0)
		sysfatal("wginit: cas failed");
}

void
wgadd(WaitGroup *wg, long n)
{
	DBG fprint(2, "wgadd %#p %ld\n", wg, n);

	long v;
	v = wg->ref;
	while(cas(&wg->ref, v, v+n) == 0)
		v = wg->ref;
}

void
wgdone(WaitGroup *wg)
{
	DBG fprint(2, "wgdone %#p\n", wg);

	if(decref(wg) < 0)
		sysfatal("wgdone: negative WaitGroup count");
	qlock(wg);
	if(rwakeupall(wg) == 0)
		; //sysfatal("wgdone: zero waiters");
	qunlock(wg);
}

void
wgwait(WaitGroup *wg)
{
	DBG fprint(2, "wgwait %#p @ %ld\n", wg, wg->ref);

	qlock(wg);
	while(!(wg->ref == 0))
		rsleep(wg);
	qunlock(wg);
}
