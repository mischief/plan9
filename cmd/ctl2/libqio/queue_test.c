#include <u.h>
#include <libc.h>
#include <thread.h>

#include "girzu.h"
#include "qio.h"

char msg[]	= "hello, world!!!!";
int msglen	= 16;	/* no nil! */

void
writeproc(void *v)
{
	int i;
	Queue *q;

	q = v;
	for(i = 0; i < 100; i++){
		qwrite(q, msg, strlen(msg));
	}
	qclose(q);
}

void
readproc(void *v)
{
	long n;
	char buf[512];
	Queue *q;

	q = v;

	while((n = qread(q, buf, sizeof(buf)-1)) > 0){
		buf[n] = 0;
		//fprint(2, "qread %s\n", buf);
	}

	//fprint(2, "qread: %r\n");
}

void
intrproc(void *v)
{
	char buf[1];
	void **vv;
	Queue *q;
	Channel *quitc;

	vv = v;

	q = vv[0];
	quitc = vv[1];

	qread(q, buf, sizeof(buf));
	sendul(quitc, 0);
	chanclose(quitc);
	threadexits(nil);
}

void
timerproc(void *v)
{
	Channel *timerc;
	ulong ms;
	void **vv;

	vv = v;

	timerc = vv[0];
	ms = (ulong)(uintptr)vv[1];

	sleep(ms);
	sendul(timerc, ms);
	chanclose(timerc);
	threadexits(nil);
}

typedef struct Context Context;
struct Context {
	WaitGroup;
	Queue *in;
	Queue *out;
	void *aux;
};

void
slowreadproc(void *v)
{
	long n, t;
	char buf[512];
	Context *ctx;

	t = 0;
	ctx = v;

	while((n = qread(ctx->in, buf, sizeof(buf)-1)) > 0){
		t += n;
		buf[n] = 0;
		//fprint(2, "qread %d %s\n", n, buf);
		sleep(100);
	}

	//fprint(2, "qread: %d %r\n", t);
	wgdone(ctx);
}

static void
q_test_slowread(void)
{
	int i, n;
	Queue *q;
	Context ctx;

	q = qopen(128, 0, nil, nil);
	wginit(&ctx, 1);
	ctx.in = q;

	proccreate(slowreadproc, &ctx, 8192);

	n = 8;
	for(i = 0; i < n; i++)
		if(qwrite(q, msg, msglen) < 0)
			sysfatal("q_test_slowread: qwrite failed: %r");

	qhangup(q, nil);
	wgwait(&ctx);
	qfree(q);
}

static void
q_test_interrupt(void)
{
	int rpid, tpid;
	Channel *quitc, *timerc;
	void *iarg[2], *targ[2];
	Queue *q;

	quitc = chancreate(sizeof(int), 0);
	timerc = chancreate(sizeof(ulong), 0);

	q = qopen(8*1024, 0, nil, nil);

	/* setup reader */
	iarg[0] = q;
	iarg[1] = quitc;
	rpid = proccreate(intrproc, iarg, 8192);

	/* setup timer */
	targ[0] = timerc;
	targ[1] = (void*)1000; /* ms */
	tpid = proccreate(timerproc, targ, 8192);

	/* fire the interrupt, and wait for it */
	//threadint(rpid);
	//qinterrupt(q);
	qclose(q);

	Alt a[] = {
		{ quitc, nil, CHANRCV },
		{ timerc, nil, CHANRCV },
		{ nil, nil, CHANEND },
	};

	switch(alt(a)){
	case 0:
		/* success */
		break;
	case 1:
		/* timer fired before interrupt succeeded */
		//abort();
		sysfatal("q_test_interrupt: timed out");
	}

	chanfree(quitc);
	chanfree(timerc);

	qfree(q);
}

static void
q_test_coalesce(void)
{
	int n;
	char buf[32];
	Queue *q;

	q = qopen(8*1024, Qcoalesce, nil, nil);

	/* 2 writes */
	if(qwrite(q, msg, msglen) < 0)
		sysfatal("q_test_coalesce: qwrite failed: %r");

	if(qwrite(q, msg, msglen) < 0)
		sysfatal("q_test_coalesce qwrite failed: %r");

	/* ensure a qread gets both of the writes */
	n = qread(q, buf, sizeof(buf));
	if(n < 0){
		fprint(2, "q_test_coalesce: short read: %r");
		qfree(q);
		return;
	}

	buf[n] = 0;

	if(n != msglen*2)
		sysfatal("q_test_coalesce: wrong read size %d", n);

	if(strncmp(buf, msg, msglen) != 0 || strncmp(buf+msglen, msg, msglen) != 0){
		fprint(2, "'%s' '%s'\n", buf, buf+msglen);
		sysfatal("q_test_coalesce: wrong message read: '%s'", buf);
	}

	qfree(q);
}

static void
q_test_rw(void)
{
	int n;
	char buf[32];
	Queue *q;

	q = qopen(8*1024, 0, nil, nil);

	/* 2 writes */
	if(qwrite(q, msg, msglen) < 0)
		sysfatal("q_test_rw: qwrite failed: %r");

	if(qwrite(q, msg, msglen) < 0)
		sysfatal("q_test_rw: qwrite failed: %r");

	/* ensure a qread gets one of the writes */
	n = qread(q, buf, sizeof(buf));
	if(n < 0){
		fprint(2, "q_test_rw: short read: %r");
		qfree(q);
		return;
	}

	buf[n] = 0;

	if(n != msglen)
		sysfatal("q_test_rw: wrong read size %d", n);

	if(strcmp(buf, msg) != 0)
		sysfatal("q_test_rw: wrong message read: '%s'", buf);

	qfree(q);
}

void
threadmain(int argc, char *argv[])
{
	ARGBEGIN{
	}ARGEND

	q_test_rw();
	q_test_coalesce();
	q_test_interrupt();
	q_test_slowread();

	//print("pass\n");

	threadexitsall(nil);
}
