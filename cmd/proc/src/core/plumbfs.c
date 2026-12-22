#include <u.h>
#include <libc.h>
#include <fcall.h>
#include <thread.h>
#include <9p.h>
#include <plumb.h>

#include "hashmap.h"

#include "forward.h"
#include "manager.h"
#include "plumbfs.h"

typedef struct MReq Mreq;

struct MReq {
	Manager *m;
	Plumbmsg *req;
	int gotit;
	Plumbmsg *reply;
	Channel *rchan;
};

static void
plumbfsopen(Req *r)
{
	PlumbFS *p;

	p = r->aux;

	assert(p);

	respond(r, nil);
}

static void
plumbfsread(Req *r)
{
	PlumbFS *p;

	p = r->aux;

	assert(p);
}

static void
plumbfswrite(Req *r)
{
	PlumbFS *p;

	p = r->aux;

	assert(p);
}

PlumbFS*
plumbfscreate(Manager *m)
{
	int r;
	char *user;
	PlumbFS *p;

	assert(m);

	user = getuser();

	p = mallocz(sizeof(PlumbFS), 1);
	if(p == nil)
		return nil;

	p->m = m;

	p->fs = mallocz(sizeof(Srv), 1);
	if(p->fs == nil)
		goto fail;

	p->fs->tree = alloctree(user, user, 0555, nil);
	if(p->fs->tree == nil)
		goto fail;

	p->root = p->fs->tree->root;
	p->ctldir = createfile(p->root, "proc", user, DMDIR|0555, nil);
	if(p->ctldir == nil)
		goto fail;

	p->ctl = createfile(p->ctldir, "ctl", user, 0600, p);
	if(p->ctl == nil)
		goto fail;

	r = hashmap_ensure_allocated(&p->mreqs, nil);
	if(r < 0)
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
plumbfsstart(PlumbFS *p)
{
	threadpostmountsrv(p->fs, "proc", "/mnt/proc", MREPL);
}
