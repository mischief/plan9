#pragma lib "libctlfs.a"

enum {
	CTLAUTH	= 0x1,
	CTLFG	= 0x2,
};

typedef struct RpcFns RpcFns;
typedef struct RpcCtx RpcCtx;

typedef void *(*Decoder)(IOchunk, int*);
typedef IOchunk (*Encoder)(void*);
typedef void (*Free)(void*);
typedef void (*RpcHandler)(RpcCtx*);

struct RpcFns {
	Decoder decode;
	Encoder encode;
	Free free;
	RpcHandler handler;
};

struct RpcCtx {
	RpcFns;
	WaitGroup *wg;
	Channel *in;		/* chan(void*) */
	Channel *out;		/* chan(void*) */
	Channel *cancel;	/* chan(char*) */
};

RpcCtx *rpcctxnew(RpcFns, WaitGroup *wg);
void rpcctxfree(RpcCtx*);

/* server functions */

typedef struct CtlFS CtlFS;
#pragma incomplete CtlFS;

CtlFS *ctlfscreate(char*, int, void*, RpcFns);
void ctlfsstartlocal(CtlFS*, char*, char*, int);
void ctlsstartnet(CtlFS*, char*);
void ctlfswait(CtlFS *fs);
