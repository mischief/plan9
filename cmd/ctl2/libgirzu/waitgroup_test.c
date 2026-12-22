#include <u.h>
#include <libc.h>
#include <thread.h>

#include "girzu.h"

void
proc(void *v)
{
	int id;
	WaitGroup *wg;

	id = threadid();
	wg = v;

	print("proc %d start\n", id);

	sleep(id*50 + (nrand(3)*5));

	wgdone(wg);

	print("proc %d exit\n", id);
}

void
thr(void *v)
{
	int id;
	Ioproc *io;
	WaitGroup *wg;

	id = threadid();
	wg = v;

	print("thr %d start\n", id);

	io = ioproc();
	iosleep(io, id*25 + (nrand(3)*5));
	closeioproc(io);

	wgdone(wg);

	print("thr %d exit\n", id);	
}

int
note(void*, char *msg)
{
	sysfatal("note: %s", msg);
	return NDFLT;
}

ulong
getul(char *s)
{
	char *p;
	ulong rv;
	rv = strtoul(s, &p, 0);
	if(p != s+strlen(s))
		sysfatal("bad number '%s'", s);
	return rv;
}

void
usage(void)
{
	fprint(2, "usage: %s [-n threads]\n", argv0);
	threadexitsall("usage");
}

void
threadmain(int argc, char *argv[])
{
	ulong rv, nproc, nthread, a;
	WaitGroup wg;

	nproc = 5;
	nthread = 5;
	a = 1000;

	ARGBEGIN{
	default:
		usage();
	case 'p':
		nproc = getul(EARGF(usage()));
		break;
	case 't':
		nthread = getul(EARGF(usage()));
		break;
	case 'a':
		a = getul(EARGF(usage()));
		break;
	}ARGEND

	threadnotify(note, 1);
	alarm(a);

	srand(truerand());

	wginit(&wg, 0);

	for(rv = 0; rv < nproc; rv++){
		wgadd(&wg, 1);
		proccreate(proc, &wg, 8192);
	}

	for(rv = 0; rv < nthread; rv++){
		wgadd(&wg, 1);
		threadcreate(thr, &wg, 8192);
	}

	wgwait(&wg);
	threadexitsall(nil);
}
