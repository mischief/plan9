#include <u.h>
#include <libc.h>
#include <thread.h>
#include <plumb.h>
#include <fcall.h>
#include <9p.h>
#include <regexp.h>

#include "exec.h"
#include "fd.h"
#include "log.h"
#include "hashmap.h"
#include "path.h"

#include "forward.h"
#include "ctlfs.h"
#include "manager.h"
#include "unit.h"
#include "service.h"

typedef struct PlumbRpc PlumbRpc;
struct PlumbRpc {
	Plumbmsg *in;
	Channel *resp;
};

struct Manager {
	CtlFS *ctlfs;
	Channel *ctlchan;	/* PlumbRpc* */

	Hashmap *units;

	Channel *waitchan;	/* Waitmsg* */
	Intmap	*waitpids;
};

int
manager_new(Manager **manager)
{
	Manager *m;

	m = mallocz(sizeof(Manager), 1);
	if(m == nil)
		return -1;

	assert(hashmap_ensure_allocated(&m->units, &string_hash_ops) >= 0);

	m->ctlchan = chancreate(sizeof(Plumbmsg*), 0);
	assert(m->ctlchan);

	m->waitchan = threadwaitchan();
	assert(m->waitchan);

	m->waitpids = allocmap(unit_incref);
	if(m->waitpids == nil){
		free(m);
		return -1;
	}

	*manager = m;

	return 0;
}

static int
manager_rpc(void *aux, char *in, int inlen, char **out, int *outlen)
{
	char *p;
	int np;
	Plumbmsg *resp;
	PlumbRpc rpc;
	Manager *m;

	assert(aux);
	assert(in);
	assert(out);
	assert(outlen);

	m = aux;

	rpc.in = plumbunpack(in, inlen);
	if(rpc.in == nil){
		werrstr("malformed plumb message");
		return -1;
	}

	rpc.resp = chancreate(sizeof(Plumbmsg*), 0);

	sendp(m->ctlchan, &rpc);
	resp = recvp(rpc.resp);
	assert(resp);

	chanclose(rpc.resp);
	chanfree(rpc.resp);

	p = plumbpack(resp, &np);
	assert(p);
	*out = p;
	*outlen = np;

	free(rpc.in);
	if(rpc.in != resp)
		free(resp);

	return 0;
}

static int
manager_load_service_dir(Manager *manager, char *srvdir)
{
	int fd, i, n;
	char *nm, path[256];
	Dir *db;
	Reprog *re;
	Unit *u;

	re = regcomp("[a-zA-Z0-1]\.(service|socket)$");
	assert(re);

	fd = open(srvdir, OREAD);
	if(fd < 0)
		return -1;

	while((n=dirread(fd, &db)) > 0){
		for(i=0; i<n; i++){
			nm = db[i].name;
			if(db[i].qid.type&QTDIR)
				continue;
			if(db[i].length <= 0)
				continue;
			if(regexec(re, nm, nil, 0) == 0)
				continue;

			log_debug("loading unit %s/%s", srvdir, nm);
			snprint(path, sizeof(path), "%s/%s", srvdir, nm);
			if(manager_load_unit(manager, path, &u) < 0)
				log_error("failed to load unit %q: %r", nm);
			else {
				hashmap_put(manager->units, nm, u);
				if(UNIT_VTABLE(u)->start(u) < 0)
					log_error("failed to start %q: %r", nm);
			}
		}
		free(db);
	}

	close(fd);

	free(re);

	return 0;
}

int
manager_setup(Manager *manager, char *srvdir)
{
	char *user;

	assert(manager);

	threadsetname("manager");

	user = getuser();
	assert(user);
	manager->ctlfs = ctlfscreate(user, "proc", "proc", "/mnt", manager, manager_rpc);
	if(manager->ctlfs == nil)
		sysfatal("failed creating ctlfs: %r");

	if(manager_load_service_dir(manager, srvdir) < 0)
		return -1;

	return 0;
}

typedef enum {
	JOB_START,
} JobType;

Cmdtab jobcmds[] = {
	{JOB_START, "start", 0},
};

static int
manager_command(Manager *m, Plumbmsg *msg)
{
	char *a;
	Cmdbuf *cb;
	Cmdtab *ct;

	a = plumblookup(msg->attr, "job");
	if(a == nil || a[0] == 0){
		werrstr("missing 'job' attribute");
		return -1;
	}

	cb = parsecmd(a, strlen(a));
	if(cb == nil)
		return -1;

	ct = lookupcmd(cb, jobcmds, nelem(jobcmds));
	free(cb);
	if(ct == nil){
		return -1;
	}

	switch(ct->index){
	case JOB_START:
		a = plumblookup(msg->attr, "command");
		if(a == nil || a[0] == 0){
			werrstr("missing 'job' attribute");
			return -1;
		}

		/* oops */
		spawn("%s", a);

		break;
	}

	return 0;
}

static int
manager_handle_waitmsg(Manager *m, Waitmsg *w)
{
	Unit *u;

	assert(m);
	assert(w);

	log_debug("child died: %d: %s", w->pid, w->msg);

	u = lookupkey(m->waitpids, (ulong)w->pid);
	if(u == nil){
		werrstr("wait message for unknown child pid %d", w->pid);
		return -1;
	}

	UNIT_VTABLE(u)->waitmsg(u, w);

	return 0;
}

int manager_run(Manager *manager)
{
	Waitmsg *wm;
	PlumbRpc *rpc;

	Alt a[] = {
		{	manager->ctlchan,	&rpc,	CHANRCV	},
		{	manager->waitchan,	&wm,	CHANRCV	},
		{	nil,				nil,	CHANEND	},
	};

	for(;;){
		log_debug("manager run");
		switch(alt(a)){
		case 0:
			if(manager_command(manager, rpc->in) < 0)
				log_error("failed to process control message: %r");

			sendp(rpc->resp, rpc->in);
			break;
		case 1:
			if(manager_handle_waitmsg(manager, wm) < 0)
				log_error("failed to handle wait message: %r");

			free(wm);
			break;
		case -1:
			fprint(2, "interrupted\n");
			abort();
		}
	}

	return 0;
}

int
manager_watch_pid(Manager *manager, Unit *u, int pid)
{
	assert(manager);
	assert(u);
	assert(pid >= 1);

	assert(caninsertkey(manager->waitpids, (ulong)pid, u) == 1);
	return 0;
}

int
manager_unwatch_pid(Manager *manager, Unit *u, int pid)
{
	Unit *value;

	assert(manager);
	assert(u);
	assert(pid >= 1);

	value = deletekey(manager->waitpids, (ulong)pid);
	assert(value);

	/* TODO: gc value */
	return 0;
}

static int
manager_load_buffer(Manager *manager, char *id, char *ubuf, Unit **ret)
{
	int r;
	Service *s;

	assert(manager);
	assert(id);
	assert(ubuf);
	assert(ret);

	s = mallocz(sizeof(Service), 1);
	if(s == nil)
		return -1;

	unit_init(s, manager);

	s->type = UNIT_SERVICE;

	s->id = strdup(id);
	if(s->id == nil){
		free(s);
		return -1;
	}

	UNIT_VTABLE(s)->init(s);

	r = UNIT_VTABLE(s)->load(s);
	if(r == -1){
		UNIT_VTABLE(s)->done(s);
		free(s->id);
		free(s);
		return -1;
	}

	*ret = s;
	return 0;
}

int
manager_load_unit(Manager *manager, const char *path, Unit **ret)
{
	int r;
	Service *s;

	assert(manager);
	assert(path);
	assert(ret);

	s = mallocz(sizeof(Service), 1);
	if(s == nil)
		return -1;

	unit_init(s, manager);

	s->type = UNIT_SERVICE;

	s->id = basename(path);
	if(s->id == nil){
		free(s);
		return -1;
	}

	s->fragment_path = strdup(path);
	if(s->fragment_path == nil){
		free(s->id);
		free(s);
		return -1;
	}

	UNIT_VTABLE(s)->init(s);

	r = UNIT_VTABLE(s)->load(s);
	if(r == -1){
		UNIT_VTABLE(s)->done(s);
		free(s->fragment_path);
		free(s->id);
		free(s);
		return -1;
	}

	*ret = s;

	return 0;
}
