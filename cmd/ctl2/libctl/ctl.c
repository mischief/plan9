#include <u.h>
#include <libc.h>
#include <plumb.h>

#include "ctl.h"

int
ctlrpc(char *file, char *in, int inlen, char **res, int *sz)
{
	int fd, n, c;
	char *out, *re, *p;

	out = nil;

	fd = open(file, ORDWR);
	if(fd < 0)
		return -1;

	if(write(fd, in, inlen) < 0)
		goto Error;

	/* finish */
	if(write(fd, in, 0) < 0)
		goto Error;

	seek(fd, 0, 0);

	*sz = 0;
	n = 8192;
	p = out = mallocz(n + 1, 1);

	if(p == nil)
		goto Error;

	while((c = read(fd, p, n)) > 0){
		p += c;
		n -= c;
		*sz += c;
		if(n == 0){
			re = realloc(out, *sz + 8192);
			if(re == nil)
				goto Error;
			out = re;
			n = 8192;
		}
	}

	close(fd);

	out[*sz] = 0;

	*res = out;

	return 0;

Error:
	free(out);
	close(fd);
	return -1;
}

Plumbmsg*
ctlrpcplumb(char *file, Plumbmsg *m)
{
	int n;
	char *p, *r;

	r = nil;

	p = plumbpack(m, &n);
	if(p == nil)
		return nil;

	if(ctlrpc(file, p, n, &r, &n) < 0)
		goto Error;

	m = plumbunpack(r, n);
	if(m == nil)
		goto Error;

	return m;

Error:
	free(p);
	free(r);
	return nil;
}

struct CtlRpc {
	int fd;
};

CtlRpc*
ctlrpcopen(char *file)
{
	CtlRpc *rpc;

	rpc = mallocz(sizeof(CtlRpc), 1);
	if(rpc == nil)
		return nil;

	rpc->fd = open(file, ORDWR);
	if(rpc->fd < 0){
		free(rpc);
		return nil;
	}

	return rpc;
}

int
ctlrpcsend(CtlRpc *rpc, char *data, int len)
{
	if(write(rpc->fd, data, len) < 0)
		return -1;
	return 0;
}

int
ctlrpcfinish(CtlRpc *rpc)
{
	char buf[1];

	return write(rpc->fd, buf, 0);
}

char*
ctlrpcrecv(CtlRpc *rpc, int *len)
{
	long c, n;
	char *p, *buf, *re;

	*len = 0;
	n = 8192;
	p = buf = mallocz(n + 1, 1);

	if(p == nil)
		return nil;

	while((c = read(rpc->fd, p, n)) > 0){
		p += c;
		n -= c;
		*len += c;
		if(n == 0){
			re = realloc(buf, *len + 8192);
			if(re == nil)
				goto Error;
			buf = re;
			n = 8192;
		}
	}

	buf[*len] = 0;
	return buf;
Error:
	free(buf);
	return nil;
}

void
ctlrpcclose(CtlRpc *rpc)
{
	close(rpc->fd);
	free(rpc);
}
