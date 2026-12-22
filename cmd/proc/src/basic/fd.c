#include <u.h>
#include <libc.h>

static int nullfd = -1;
static QLock nullql;

int
fd_null(void){
	qlock(&nullql);
	if(nullfd == -1)
		nullfd = open("/dev/null", ORDWR);

	assert(nullfd >= 0);
	qunlock(&nullql);
	return nullfd;
}

int
fd_dup(int fd, ...)
{
	int mfd, n, i;
	va_list arg;
	Dir *dir;

	va_start(arg, fd);
	for(mfd = 0; fd >= 0; fd = va_arg(arg, int), mfd++)
		if(fd != mfd)
			if(dup(fd, mfd) < 0)
				return -1;

	va_end(arg);
	if((fd = open("/fd", OREAD)) < 0)
		sysfatal("open: %r");
	n = dirreadall(fd, &dir);
	for(i=0; i<n; i++){
		if(strstr(dir[i].name, "ctl"))
			continue;
		fd = atoi(dir[i].name);
		if(fd >= mfd)
			close(fd);
	}
	free(dir);

	return 0;
}

int
fd_post(const char *name, int pfd)
{
	int fd;
	char buf[80];

	snprint(buf, sizeof buf, "/srv/%s", name);
	fd = create(buf, OWRITE|ORCLOSE|OCEXEC, 0600);
	if(fd < 0)
		return -1;

	if(fprint(fd, "%d", pfd) < 0){
		close(fd);
		return -1;
	}

	return 0;
}
