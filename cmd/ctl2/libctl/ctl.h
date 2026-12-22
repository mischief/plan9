#pragma lib "libctl.a"

/*
typedef struct Plumbmsg Plumbmsg;
#pragma incomplete Plumbmsg
*/

int ctlrpc(char*, char*, int, char**, int*);
Plumbmsg* ctlrpcplumb(char*, Plumbmsg*);

typedef struct CtlRpc CtlRpc;
#pragma incomplete CtlRpc;
CtlRpc *ctlrpcopen(char *path);
int ctlrpcsend(CtlRpc*, char*, int);
int ctlrpcfinish(CtlRpc*);
char *ctlrpcrecv(CtlRpc*, int*);
void ctlrpcclose(CtlRpc*);
