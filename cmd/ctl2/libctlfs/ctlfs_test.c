#include <u.h>
#include <libc.h>
#include <thread.h>
#include <plumb.h>

#include <bench.h>

#include "ctlfs.h"

static void*
testdec(IOchunk chunk, int *more)
{
	long n;
	char *buf, *p;
	IOchunk *c;

	buf = malloc(chunk.len);
	assert(buf != nil);
	c = malloc(sizeof(IOchunk));
	assert(c != nil);
	c->addr = buf;
	c->len = chunk.len;
	memmove(buf, chunk.addr, chunk.len);
	return c;
}

static IOchunk
testenc(void *v)
{
	IOchunk *c, r;
	c = v;
	r.addr = malloc(c->len);
	assert(r.addr != nil)
	memmove(r.addr, c->addr, c->len);
	r.len = c->len;
	return r;
}

static void
testfree(void *v)
{
	IOchunk *c;
	c = v;
	free(c->addr);
	free(c);
}

static void
testhandler(RpcCtx *ctx)
{
}

static int
plumbrpc(void *aux, char *in, int inlen, char **output, int *outlen)
{
	Plumbmsg *m;
	char *p;
	int np;

	USED(aux);

	m = plumbunpack(in, inlen);
	if(m == nil){
		werrstr("malformed plumb message");
		return -1;
	}

	p = plumbpack(m, &np);
	if(p == nil){
		free(m);
		return -1;
	}

	*output = p;
	*outlen = np;

	free(m);
	return 0;
}

CtlFS*
setupctl(void)
{
	char *user;
	CtlFS *fs;
	RpcFns fns;

	user = getuser();
	assert(user);

	fns = (RpcFns){testdec, testenc, testfree, testhandle};

	fs = ctlfscreate(user, "ctlfs", "ctltest", "/n", nil, fns);
	assert(fs);

	ctlfsstart(fs);

	return fs;
}

CtlFS *fs;

static Plumbmsg*
rpcsendtext(char *file, char *src, char *dst, char *wdir, char *data)
{
	Plumbmsg m;

	m.src = src;
	m.dst = dst;
	m.wdir = wdir;
	m.type = "text";
	m.attr = nil;
	m.ndata = strlen(data);
	m.data = data;
	return ctlrpc(file, &m);
}

static void
test_ctlfs(void)
{
	char buf[512];;
	int fd;
	long r;
	Plumbmsg *resp;

/*
	fd = open("/n/ctlfs/ctl", ORDWR);
	assert(fd);

	r = plumbsendtext(fd, "test", "ctl", "/", "foo");
	assert(r >= 0);

	assert(seek(fd, 0, 0) == 0);

	r = read(fd, buf, sizeof(buf));
	assert(r > 0);

	close(fd);

	resp = plumbunpack(buf, r);
*/

	resp = rpcsendtext("/n/ctlfs/ctl", "test", "ctl", "/", "foo");
	assert(resp);
	r = strncmp(resp->data, "foo", 3);
	assert(r == 0);

	free(resp);
}

static void
bench_ctlfs(B *b)
{
	int i, fd;
	long r;
	char buf[512];
	Plumbmsg *resp;

	benchreset(b);

	for(i = 0; i < b->N; i++){
/*
		fd = open("/n/ctlfs/ctl", ORDWR);
		assert(fd);

		r = plumbsendtext(fd, "test", "ctl", "/", "foo");
		assert(r >= 0);

		assert(seek(fd, 0, 0) == 0);

		r = read(fd, buf, sizeof(buf));
		assert(r > 0);

		close(fd);

		resp = plumbunpack(buf, r);
*/
		resp = rpcsendtext("/n/ctlfs/ctl", "test", "ctl", "/", "foo");
		assert(resp);
		r = strncmp(resp->data, "foo", 3);
		assert(r == 0);

		free(resp);
	}

	close(fd);
}

void
threadmain(int argc, char *argv[])
{
	ARGBEGIN{
	}ARGEND

	rfork(RFNAMEG|RFENVG);

	fs = setupctl();

	test_ctlfs();

/**/
	benchinit();
	bench("ctlfs", bench_ctlfs);
/**/

	ctlfsend(fs);

	threadexitsall(nil);
}
