#include <u.h>
#include <libc.h>
#include <thread.h>
#include <plumb.h>

#include "ctlfs.h"

typedef struct PlumbCtl PlumbCtl;
struct PlumbCtl {
	char data[512];
};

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

static void
test_ctlfs(void)
{
	char *user, buf[512];;
	int fd;
	long r;
	CtlFS *fs;
	PlumbCtl *ctl;
	Plumbmsg *resp;

	user = getuser();
	assert(user);

	ctl = mallocz(sizeof(PlumbCtl), 1);
	assert(ctl);

	fs = ctlfscreate(user, "ctlfs", "ctltest", "/n", ctl, plumbrpc);
	assert(fs);

	ctlfsstart(fs);

	fd = open("/n/ctlfs/ctl", ORDWR);
	assert(fd);

	r = plumbsendtext(fd, "test", "ctl", "/", "foo");
	assert(r >= 0);

	assert(seek(fd, 0, 0) == 0);

	r = read(fd, buf, sizeof(buf));
	assert(r > 0);

	close(fd);

	resp = plumbunpack(buf, r);
	assert(resp);
	r = strncmp(resp->data, "foo", 3);
	assert(r == 0);

	free(resp);

	ctlfsend(fs);
}

void
threadmain(int argc, char *argv[])
{
	ARGBEGIN{
	}ARGEND

	test_ctlfs();

	threadexitsall(nil);
}
