#include <u.h>
#include <libc.h>
#include <plumb.h>

static char *ctlpath = "/mnt/proc/ctl";

static int debug = 0;
static int dryrun = 0;

static int
Plumbfmt(Fmt *f)
{
		int n;
        Plumbmsg *p;
		Plumbattr *a;

		n = 0;
        p = va_arg(f->args, Plumbmsg*);

		n += fmtprint(f, "src : %s\n", p->src);
		n += fmtprint(f, "dst : %s\n", p->dst);
		n += fmtprint(f, "wdir: %s\n", p->wdir);
		n += fmtprint(f, "type: %s\n", p->type);

		a = p->attr;
		while(a != nil){
			n += fmtprint(f, "%s = %q\n", a->name, a->value);
			a = a->next;
		}

		n += fmtprint(f, "data: %d bytes\n", p->ndata);
		n += fmtprint(f, "%.*s", p->ndata, p->data);
		
        return n;
}

static void
comm(Plumbmsg *m)
{
	int fd, pn;
	char *p;
	Plumbmsg *resp;

	p = plumbpack(m, &pn);
	if(p == nil)
		sysfatal("plumbpack: %r");

	if(debug)
		fprint(2, "sending:\n%p", p);

	if(dryrun)
		return;

	fd = open(ctlpath, ORDWR|OCEXEC);
	if(fd < 0)
		sysfatal("open %s: %r", ctlpath);

	if(write(fd, p, pn) < 0)
		sysfatal("write %s: %r", ctlpath);

	seek(fd, 0, 0);

	resp = plumbrecv(fd);
	if(resp == nil)
		sysfatal("read %s: %r", ctlpath);

	if(debug)
		fprint(2, "received:\n%p", p);

	close(fd);
}

static void*
emalloc(ulong size)
{
	void *v;

	v = mallocz(size, 1);
	if(v == nil)
		sysfatal("out of memory: %r");

	return v;
}

static char*
estrdup(char *s)
{
	char *ns;

	ns = strdup(s);

	if(ns == nil)
		sysfatal("out of memory: %r");

	return ns;
}

static void
attr(Plumbmsg *m, char *k, char *v)
{
	Plumbattr *a;

	assert(m);
	assert(k);
	assert(v);

	a = emalloc(sizeof(*a));
	a->name = estrdup(k);
	a->value = estrdup(v);

	m->attr = plumbaddattr(m->attr, a);
}

static void
usage(void)
{
	fprint(2, "usage: %s [-d] [-n]\n", argv0);
	exits("usage");
}

void
main(int argc, char *argv[])
{
	char buf[256];
	Plumbmsg msg;

	quotefmtinstall();
	fmtinstall('p', Plumbfmt);

	ARGBEGIN{
	case 'c':
		ctlpath = EARGF(usage());
		break;
	case 'd':
		debug++;
		break;
	case 'n':
		dryrun++;
		break;
	default:
		usage();
	}ARGEND

	snprint(buf, sizeof(buf), "%s", "/bin/sleep 10");

	attr(&msg, "job", "start");
	attr(&msg, "restart", "always");
	attr(&msg, "command", buf);

	comm(&msg);

	exits(nil);
}
