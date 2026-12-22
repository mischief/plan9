#include <u.h>
#include <libc.h>
#include <plumb.h>

#include <ctl.h>

char ctl[] = "/n/echo/ctl";

void
pp(Plumbmsg *reply)
{
	Plumbattr *attr;

	print("src=%q\n", reply->src);
	print("dst=%q\n", reply->dst);
	print("wdir=%q\n", reply->wdir);
	print("type=%q\n", reply->type);
	for(attr=reply->attr; attr != nil; attr = attr->next)
		print("%s=%q\n", attr->name, attr->value);
	print("%.*s\n", reply->ndata, reply->data);
}

void
usage(void)
{
	fprint(2, "usage: %s [-a key=value] ctl text\n", argv0);
	exits("usage");
}

void
main(int argc, char *argv[])
{
	int n;
	char wd[256], *p;
	Plumbattr *attr;
	Plumbmsg *msg, *reply;
	CtlRpc *rpc;

	attr = nil;

	ARGBEGIN{
	default:
		usage();
	case 'a':
		attr = plumbaddattr(attr, plumbunpackattr(EARGF(usage())));
		break;
	}ARGEND

	if(argc != 1)
		usage();

	quotefmtinstall();

	msg = mallocz(sizeof(*msg), 1);
	if(msg == nil)
		sysfatal("mallocz: %r");

	msg->src = "ctl";
	msg->dst = "echo";
	msg->wdir = getwd(wd, sizeof(wd));
	msg->type = "text";
	msg->attr = attr;
	msg->ndata = strlen(argv[0]);
	msg->data = argv[0];

	rpc = ctlrpcopen(ctl);
	if(rpc == nil)
		sysfatal("ctlrpcopen: %r");

	p = plumbpack(msg, &n);
	if(p == nil)
		sysfatal("plumbpack: %r");

	if(ctlrpcsend(rpc, p, n) < 0)
		sysfatal("ctlrpcsend: %r");

	if(ctlrpcsend(rpc, p, n) < 0)
		sysfatal("ctlrpcsend: %r");

	free(p);

	if(ctlrpcfinish(rpc) < 0)
		sysfatal("ctlrpcsend: %r");

	p = ctlrpcrecv(rpc, &n);
	if(p == nil)
		sysfatal("ctlrpcrecv: %r");

	reply = plumbunpack(p, n);
	if(reply == nil)
		sysfatal("plumbunpack: %r");

	pp(reply);
	free(p);
	plumbfree(reply);

	p = ctlrpcrecv(rpc, &n);
	if(p == nil)
		sysfatal("ctlrpcrecv: %r");

	reply = plumbunpack(p, n);
	if(reply == nil)
		sysfatal("plumbunpack: %r");

	pp(reply);
	free(p);
	plumbfree(reply);

	ctlrpcclose(rpc);

	//reply = ctlrpcplumb(ctl, msg);
	//plumbfree(msg);

	exits(nil);
}
