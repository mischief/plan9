#include <u.h>
#include <libc.h>
#include <fcall.h>
#include <thread.h>
#include <9p.h>

#include "ctlfs.h"

struct CtlFS {
	char *srvname;
	char *mountpoint;
	void *aux;
	Srv *fs;
	File *root;
	File *ctldir;
	File *ctl;

	Intmap *mreqs;

	CtlRpc rpc;
};

typedef struct CReq CReq;

struct CReq {
	int inlen;
	char *in;
	int outlen;
	int outoff;
	char *out;
	char err[ERRMAX];
};

static void
ctlfsopen(Req *r)
{
	CtlFS *p;
	CReq *cr;

	p = r->fid->file->aux;

	assert(p);

	cr = emalloc9p(sizeof(CReq));
	assert(insertkey(p->mreqs, r->fid->fid, cr) == nil);

	respond(r, nil);
}

/* append to rpc request buffer */
static void
ctlfswrite(Req *r)
{
	CtlFS *p;
	CReq *cr;

	p = r->fid->file->aux;

	assert(p);

	/* update CReq */
	cr = lookupkey(p->mreqs, r->fid->fid);
	assert(cr);

	/* don't let messages go on forever */
	if(cr->inlen + r->ifcall.count >= 10*1024*1024){
		strncpy(cr->err, "rpc too large", sizeof(cr->err));
		respond(r, cr->err);
		return;
	}

	cr->in = erealloc9p(cr->in, cr->inlen + r->ifcall.count);
	memcpy(cr->in + cr->inlen, r->ifcall.data, r->ifcall.count);
	cr->inlen += r->ifcall.count;

	r->ofcall.count = r->ifcall.count;

	respond(r, nil);
}

/* executes rpc */
static void
ctlfsread(Req *r)
{
	int rv;
	CtlFS *p;
	CReq *cr;

	p = r->fid->file->aux;

	assert(p);

	/* update CReq */
	cr = lookupkey(p->mreqs, r->fid->fid);
	assert(cr);

	if(cr->err[0] != '\0'){
		respond(r, cr->err);
		return;
	}

	/* execute rpc if it hasn't been done already */
	if(cr->out == nil){
		srvrelease(r->srv);
		rv = p->rpc(p->aux, cr->in, cr->inlen, &cr->out, &cr->outlen);
		srvacquire(r->srv);
		if(rv < 0){
			rerrstr(cr->err, sizeof(cr->err));
			respond(r, cr->err);
			return;
		}
	}

	readbuf(r, cr->out, cr->outlen);
	respond(r, nil);
}

void
ctlfsdestroyfid(Fid *fid)
{
	CtlFS *p;
	CReq *cr;

	if(fid->file == nil || fid->file->aux == nil)
		return;

	p = fid->file->aux;
	cr = deletekey(p->mreqs, fid->fid);
	free(cr->in);
	free(cr->out);
	free(cr);
}

CtlFS*
ctlfscreate(char *user, char *dirname, char *srvname, char *mountpoint, void *aux, CtlRpc rpc)
{
	CtlFS *p;

	assert(user);
	assert(aux);
	assert(write);
	assert(read);

	p = mallocz(sizeof(CtlFS), 1);
	if(p == nil)
		return nil;

	p->srvname = estrdup9p(srvname);
	p->mountpoint = estrdup9p(mountpoint);

	p->aux = aux;
	p->rpc = rpc;

	p->fs = mallocz(sizeof(Srv), 1);
	if(p->fs == nil)
		goto fail;

	p->fs->open = ctlfsopen;
	p->fs->read = ctlfsread;
	p->fs->write = ctlfswrite;
	p->fs->destroyfid = ctlfsdestroyfid;

	p->fs->tree = alloctree(user, user, 0555, nil);
	if(p->fs->tree == nil)
		goto fail;

	p->root = p->fs->tree->root;
	p->ctldir = createfile(p->root, dirname, user, DMDIR|0555, nil);
	if(p->ctldir == nil)
		goto fail;

	p->ctl = createfile(p->ctldir, "ctl", user, 0600, p);
	if(p->ctl == nil)
		goto fail;

	p->mreqs = allocmap(nil);
	if(p->mreqs == nil)
		goto fail;

	return p;

fail:
	if(p){
		if(p->ctl)
			removefile(p->ctl);
		if(p->ctldir)
			removefile(p->ctldir);
		if(p->fs && p->fs->tree)
			freetree(p->fs->tree);
		free(p->fs);
	}
	free(p);
	return nil;
}

void
ctlfsstart(CtlFS *fs)
{
	/* try not to mix up files */
	rfork(RFFDG);
	threadpostmountsrv(fs->fs, fs->srvname, fs->mountpoint, MREPL);
}

void
ctlfsend(CtlFS *fs)
{
	assert(fs);

	if(fs->mountpoint != nil){
		unmount(fs->srvname, fs->mountpoint);
		if(fs->srvname != nil)
			remove(fs->srvname);
	}

	free(fs->srvname);
	free(fs->mountpoint);

	/* TODO: cleanup srv */
	freemap(fs->mreqs, nil);
}
