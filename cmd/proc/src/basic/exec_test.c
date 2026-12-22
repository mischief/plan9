#include <u.h>
#include <libc.h>
#include <thread.h>

#include "exec.h"

int mainstacksize = 128 * 1024;

Channel *waitchan;

void
test_exec_args(void)
{
	int r;
	Exec *e;

	assert(exec_init(&e) >= 0);
	r = exec_args(e, "/bin/echo foo 'bar baz'");
	assert(r >= 0);

	assert(e->argv != nil);
	assert(e->argv[0] != nil);

	r = strcmp(e->path, "/bin/echo");
	assert(r == 0);
	r = strcmp(e->argv[0], "/bin/echo");
	assert(r == 0);
	r = strcmp(e->argv[1], "foo");
	assert(r == 0);
	r = strcmp(e->argv[2], "bar baz");
	assert(r == 0);
	assert(e->argv[3] == nil);
	exec_done(e);
	free(e);
}

void
test_exec_spawn(void)
{
	Exec *e;
	int p[2], r, pid;
	Waitmsg *m;
	char buf[64], *s;

	if(waitchan == nil)
		waitchan = threadwaitchan();

	assert(pipe(p) >= 0);

	assert(exec_init(&e) >= 0);
	r = exec_args(e, "/bin/echo foo 'bar baz'");
	assert(r >= 0);

	e->stdout_fd = p[1];

	pid = exec_spawn(e);
	assert(pid > 0);

	close(p[1]);

	r = read(p[0], buf, sizeof(buf));
	assert(r > 0);

	s = strstr(buf, "foo bar baz");
	assert(s != nil);

	assert(recv(waitchan, &m) > 0);
	assert(m->pid == pid);
	assert(strlen(m->msg) == 0);
	free(m);
}

void
threadmain(int argc, char *argv[])
{
	ARGBEGIN{
	}ARGEND

	test_exec_args();
	test_exec_spawn();

	exits(nil);
}
