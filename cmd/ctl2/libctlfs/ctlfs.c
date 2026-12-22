#include <u.h>
#include <libc.h>
#include <plumb.h>
#include <fcall.h>
#include <thread.h>
#include <9p.h>

#include "girzu.h"
#include "qio.h"
#include "ctlfs.h"

int ctlfsdebug = 0;

#define DBG if(ctlfsdebug)

struct CtlFS {
	WaitGroup;

	int flags;

	void *aux;
	RpcFns fns;

	Srv *fs;
};

typedef struct CReq CReq;

struct CReq {
	WaitGroup;
	RpcCtx *ctx;
	int htid;
	int etid;

	char err[ERRMAX];

	int inlen;
	char *in;

	Queue *oq;

	Reqqueue *irq;
	Reqqueue *orq;
};

static void
ctlfsattach(Req *r)
{
	CtlFS *p;

	p = r->srv->aux;

	if((p->flags & CTLAUTH) != 0 && authattach(r) < 0)
		return;
	respond(r, nil);
}

static void
ctlfsauth(Req *r)
{
	CtlFS *p;

	p = r->srv->aux;
	if((p->flags & CTLAUTH) == 0)
		respond(r, "no authentication required");
	else
		auth9p(r);
}

static void
rpcthread(void *v)
{
	RpcCtx *ctx;

	threadsetname("rpcproc");

	ctx = v;

	ctx->handler(ctx);
	wgdone(ctx->wg);
}

static void
encthread(void *v)
{
	int rv;
	void *p;
	IOchunk chunk;
	CReq *cr;
	RpcCtx *ctx;
	char err[ERRMAX];

	threadsetname("encproc");

	cr = v;
	ctx = cr->ctx;

	while(recv(ctx->out, &p) > 0){
		fprint(2, "encthread recv %#p\n", p);
		chunk = ctx->encode(p);
		ctx->free(p);
		if(chunk.addr == nil){
			rerrstr(err, sizeof(err));
			snprint(cr->err, sizeof(cr->err), "%r");
			qhangup(cr->oq, cr->err);
			break;
		}

		rv = qwrite(cr->oq, chunk.addr, chunk.len);
		free(chunk.addr);
		if(rv < 0)
			break;
		/* ugh */
		if(qwrite(cr->oq, &v, 0) < 0)
			break;
	}

	qhangup(cr->oq, nil);

	fprint(2, "encthread exiting: %r\n");
	wgdone(cr);
}

static void
ctlfsopen(Req *r)
{
	CtlFS *fs;
	CReq *cr;

	if((r->fid->qid.type & QTDIR) != 0){
		respond(r, nil);
		return;
	}

	if(r->fid->file == nil)
		respond(r, "not a file");

	fs = r->srv->aux;

	assert(r->fid->aux == nil);
	cr = emalloc9p(sizeof(CReq));
	wginit(&cr->WaitGroup, 2);
	cr->ctx = rpcctxnew(fs->fns, &cr->WaitGroup);
	cr->htid = proccreate(rpcthread, cr->ctx, mainstacksize);
	cr->etid = proccreate(encthread, cr, mainstacksize);
	cr->oq = qopen(64*1024, 0, nil, nil);
	if(cr->oq == nil){
		responderror(r);
		return;
	}

	cr->irq = reqqueuecreate();
	cr->orq = reqqueuecreate();

	r->fid->aux = cr;

	respond(r, nil);
}

static int
trydec(CReq *cr)
{
	void *decv;
	int more;

	decv = cr->ctx->decode((IOchunk){cr->in, cr->inlen}, &more);
	if(decv == nil){
		if(more == 0){
			free(cr->in);
			cr->in = nil;
			cr->inlen = -1;
			snprint(cr->err, sizeof(cr->err), "%r");
			return -1;
		}

		/* need more data */
		return 0;
	}

	free(cr->in);
	cr->in = nil;
	cr->inlen = 0;

	if(sendp(cr->ctx->in, decv) < 0){
		cr->ctx->free(decv);
		return -1;
	}

	return 0;
}

static void
writeq(Req *r)
{
	CReq *cr;

	cr = r->fid->aux;

	if(cr->inlen == -1){
		if(cr->err[0] == '\0')
			strcpy(cr->err, "write to closed rpc");
		respond(r, cr->err);
		return;
	}

	/* don't let messages go on forever */
	if(cr->inlen + r->ifcall.count >= 128*1024){
		strncpy(cr->err, "rpc too large", sizeof(cr->err));
		respond(r, cr->err);
		return;
	}

	/* zero length write: close rpc */
	if(r->ifcall.count == 0){
		cr->inlen = -1;
		eclose(cr->ctx->cancel);
		respond(r, nil);
		return;
	}

	cr->in = erealloc9p(cr->in, cr->inlen + r->ifcall.count);
	memcpy(cr->in + cr->inlen, r->ifcall.data, r->ifcall.count);
	cr->inlen += r->ifcall.count;

	if(trydec(cr) < 0){
		responderror(r);
		return;
	}

	r->ofcall.count = r->ifcall.count;

	respond(r, nil);
}

/* append to rpc request buffer */
static void
ctlfswrite(Req *r)
{
	CReq *cr;

	if((r->fid->qid.type & QTAUTH) != 0){
		authwrite(r);
		return;
	}

	cr = r->fid->aux;
	assert(cr != nil);

	/* closed for business */
	if(cr->err[0] != '\0'){
		respond(r, cr->err);
		return;
	}

	reqqueuepush(cr->irq, r, writeq);
}

static void
readq(Req *r)
{
	long n;
	CReq *cr;

	cr = r->fid->aux;

	n = qread(cr->oq, r->ofcall.data, r->ifcall.count);
	if(n < 0){
		responderror(r);
		return;
	}

	r->ofcall.count = n;
	respond(r, nil);
}

static void
ctlfsread(Req *r)
{
	CReq *cr;

	if((r->fid->qid.type & QTAUTH) != 0){
		authread(r);
		return;
	}

	cr = r->fid->aux;
	assert(cr != nil);

	if(cr->err[0] != '\0'){
		respond(r, cr->err);
		return;
	}

	reqqueuepush(cr->orq, r, readq);
}

void
ctlfsflush(Req *r)
{
	Req *or;
	CReq *cr;

	or = r->oldreq;

	if(or->fid->qid.type & QTAUTH != 0){
		respond(r, nil);
		return;
	}

	if(or->fid->file == nil){
		respond(r, nil);
		return;
	}

	cr = or->fid->aux;

	switch(or->ifcall.type){
	default:
		fprint(2, "don't know how to flush oldreq %F\n", &or->ifcall);
		abort();
	case Twrite:
		reqqueueflush(cr->irq, or);
		break;
	case Tread:
		reqqueueflush(cr->orq, or);
		break;
	}

	respond(r, nil);
}

void
ctlfsdestroyfid(Fid *fid)
{
	CReq *cr;

	if((fid->qid.type & QTAUTH) != 0){
		authdestroy(fid);
		return;
	}

	cr = fid->aux;
	if(cr == nil)
		return;

	eclose(cr->ctx->cancel);
	wgwait(cr);
	rpcctxfree(cr->ctx);
	/* cr->in freed by trydec */
	cr->inlen = 0;
	qfree(cr->oq);
	reqqueuefree(cr->irq);
	reqqueuefree(cr->orq);
	memset(cr, 0, sizeof(*cr));
	free(cr);
}

static void
ctlfsstart(Srv *s)
{
	USED(s);
	/*
	CtlFS *fs;

	fs = s->aux;

	wgadd(fs, 1);
	*/
}

static void
ctlfsend(Srv *s)
{
	CtlFS *fs;

	fs = s->aux;

	wgdone(fs);
}

CtlFS*
ctlfscreate(char *user, int flags, void *aux, RpcFns rpc)
{
	Tree *t;
	File *f;
	CtlFS *p;

	t = nil;
	f = nil;

	assert(rpc.decode != nil);
	assert(rpc.encode != nil);
	assert(rpc.handler != nil);

	if(user == nil)
		user = "ctl";

	p = mallocz(sizeof(CtlFS), 1);
	if(p == nil)
		return nil;

	/* +1 for ctlfswait sync */
	wginit(p, 1);

	p->flags = flags;
	p->aux = aux;
	p->fns = rpc;

	p->fs = mallocz(sizeof(Srv), 1);
	if(p->fs == nil)
		goto fail;

	p->fs->aux = p;
	p->fs->attach = ctlfsattach;
	p->fs->auth = ctlfsauth;
	p->fs->open = ctlfsopen;
	p->fs->read = ctlfsread;
	p->fs->write = ctlfswrite;
	p->fs->flush = ctlfsflush;
	p->fs->destroyfid = ctlfsdestroyfid;
	p->fs->start = ctlfsstart;
	p->fs->end = ctlfsend;

	t = alloctree(user, user, 0555, nil);
	if(t == nil)
		goto fail;

	p->fs->tree = t;

	f = createfile(t->root, "ctl", user, 0600, nil);
	if(f == nil)
		goto fail;

	closefile(f);

	return p;

fail:
	if(f != nil)
		removefile(f);
	if(t != nil)
		freetree(t);
	if(p)
		free(p->fs);
	free(p);
	return nil;
}

void
ctlfsstartlocal(CtlFS *fs, char *srvname, char *mountpoint, int mntflags)
{
	if(mntflags == 0)
		mntflags = MREPL;

	/* try not to mix up files */
	if((fs->flags & CTLFG) != 0){
		//rfork(RFFDG|RFNOTEG);
		fs->fs->leavefdsopen++;
	}

	threadpostmountsrv(fs->fs, srvname, mountpoint, mntflags);
}

void
ctlfsstartnet(CtlFS *fs, char *network)
{
	threadlistensrv(fs->fs, network);
}

void
ctlfswait(CtlFS *fs)
{
	assert(fs != nil);

	/*
	 * shutdown procedure ..
	 *
	 * 1. stop responding to rpcs, return errors
	 * 2. wait for all outstanding reqs to finish,
	 * or forcibly stop/interrupt
	 * 3. close srv infd/outfd
	 * 4. wgwait for srv
	 */

	wgwait(fs);

	/* TODO: cleanup Srv */

	free(fs);
}

RpcCtx*
rpcctxnew(RpcFns fns, WaitGroup *wg)
{
	RpcCtx *ctx;

	ctx = mallocz(sizeof(RpcCtx), 1);
	if(ctx == nil)
		return nil;

	ctx->RpcFns = fns;
	ctx->wg = wg;

	ctx->in = chancreate(sizeof(void*), 0);
	ctx->out = chancreate(sizeof(void*), 0);
	ctx->cancel = chancreate(sizeof(ulong), 0);

	return ctx;
}

void
rpcctxfree(RpcCtx *ctx)
{
	chanfree(ctx->in);
	chanfree(ctx->out);
	chanfree(ctx->cancel);
	memset(ctx, 0, sizeof(*ctx));
	free(ctx);
}
