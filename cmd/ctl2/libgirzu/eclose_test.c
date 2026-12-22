#include <u.h>
#include <libc.h>
#include <thread.h>

#include "girzu.h"

int
note(void*, char *msg)
{
	sysfatal("note: %s", msg);
	return NDFLT;
}

void
usage(void)
{
	fprint(2, "usage: %s\n", argv0);
	threadexitsall("usage");
}

typedef struct Context Context;
struct Context {
	WaitGroup;
	Channel *in;
	Channel *out;
	Channel *cancel;
};

void
proc(void *v)
{
	ulong i;
	int id, rv;
	Context *ctx;

	id = threadid();
	ctx = v;

	while((rv = recv(ctx->in, &i)) == 1){
		print("%d: recv %lud\n", id, i);
		sendul(ctx->out, i*2);
		if(i == 5)
			break;

	}

	eclose(ctx->cancel);

	print("proc: exited rv=%d %d %d %d\n", rv, chanclosing(ctx->in), chanclosing(ctx->out), chanclosing(ctx->cancel));

	wgdone(ctx);
	threadexits(nil);
}

void
threadmain(int argc, char *argv[])
{
	ulong in, out;
	int id, rv;
	Context ctx;

	ARGBEGIN{
	default:
		usage();
	}ARGEND

	threadnotify(note, 1);
	alarm(1000);

	in = 1;
	out = 0;

	id = threadid();

	wginit(&ctx, 1);
	ctx.in = chancreate(sizeof(ulong), 0);
	ctx.out = chancreate(sizeof(ulong), 0);
	ctx.cancel = chancreate(sizeof(ulong), 0);

	Alt a[] = {
	[0]	{	ctx.in,		&in,	CHANSND	},
	[1]	{	ctx.out,	&out,	CHANRCV	},
	[2]	{	ctx.cancel,	nil,	CHANRCV	},
	[3]	{	nil,		nil,	CHANEND	},
	};

	threadcreate(proc, &ctx, 8192);

	for(;;){
		rv = alt(a);
		fprint(2, "%d: alt = %d\n", id, rv);
		switch(rv){
			case -1:
				sysfatal("alt: %r");
			case 0:
				in++;
				break;
			case 1:
				print("%d: out: %lud\n", id, out);
				if(out == 6){
					print("cancel child\n");
					chanclose(ctx.in);
				}
				break;
			case 2:
				print("%d: cancelled\n", id);

				chanclose(ctx.in);
				chanclose(ctx.out);

				altnop(a, nelem(a));
				break;
			case 3:
				goto fin;
		}
	}
fin:

	wgwait(&ctx);

	chanfree(ctx.in);
	chanfree(ctx.out);
	chanfree(ctx.cancel);

	threadexitsall(nil);
}
