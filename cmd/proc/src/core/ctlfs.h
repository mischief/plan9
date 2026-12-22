typedef int (*CtlRpc)(void *aux, char *in, int inlen, char **out, int *outlen);
typedef struct CtlFS CtlFS;
#pragma incomplete CtlFS;

CtlFS *ctlfscreate(char *user, char *dirname, char *srvname, char *mountpoint, void *aux, CtlRpc rpc);
void ctlfsstart(CtlFS *fs);
void ctlfsend(CtlFS *fs);
