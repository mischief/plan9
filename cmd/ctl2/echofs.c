#include <u.h>
#include <libc.h>
#include <plumb.h>
#include <thread.h>

#include "girzu.h"
#include "qio.h"
#include "ctlfs.h"

extern int chatty9p;

static void*
pdec(IOchunk c, int *m)
{
	return plumbunpackpartial(c.addr, c.len, m);
}

static IOchunk
penc(void *v)
{
	int len;
	IOchunk chunk;
	Plumbmsg *m;

	m = v;

	chunk.addr = plumbpack(m, &len);
	chunk.len = len;
	return chunk;
}

static void
pfree(void *v)
{
	Plumbmsg *m;

	m = v;
	plumbfree(m);
}

static void
phandler(RpcCtx *ctx)
{
	int rv;
	Plumbmsg *m;

	enum { CIN, COUT, CCANCEL, CEND };
	Alt a[CEND+1] = {
	[CIN]		{ ctx->in,		&m,		CHANRCV },
	[COUT]		{ ctx->out,		&m,		CHANNOP },
	[CCANCEL]	{ ctx->cancel,	nil, 	CHANRCV },
	[CEND]		{ nil,			nil,	CHANEND	},
	};

	for(;;){
		rv = alt(a);
		fprint(2, "phandler: rv=%d\n", rv);
		switch(rv){
		case CIN:
			a[CIN].op = CHANNOP;
			a[COUT].op = CHANSND;
			break;
		case COUT:
			a[CIN].op = CHANRCV;
			a[COUT].op = CHANNOP;
			break;
		case CCANCEL:
			chanclose(ctx->out);
			altnop(a, nelem(a));
			break;
		case CEND:
			goto fin;
		}
	}

fin:

	fprint(2, "phandler exiting: %r\n");
}

int
intr(void*, char *msg)
{
	sysfatal("note: %s: %r", msg);
	return NDFLT;
}

void
usage(void)
{
	fprint(2, "usage: %s\n", argv0);
	threadexitsall("usage");
}

void
threadmain(int argc, char *argv[])
{
	int flags;
	RpcFns fns;
	CtlFS *fs;

	flags = 0;

	ARGBEGIN{
	default:
		usage();
	case 'D':
		chatty9p++;
		break;
	case 'F':
		flags |= CTLFG;
		break;
	case 'A':
		flags |= CTLAUTH;
		break;
	}ARGEND

	fns = (RpcFns){pdec, penc, pfree, phandler};

	fs = ctlfscreate(getuser(), /*CTLAUTH |*/ fg, nil, fns);
	if(fs == nil)
		sysfatal("ctlfscreate: %r");

	ctlfsstartlocal(fs, "echo", /*"/n/echo"*/ nil, 0);

	if(fg){
		threadnotify(intr, 1);
		ctlfswait(fs);
		fprint(2, "ctlfs ended\n");
	}

	threadexits(nil);
}
