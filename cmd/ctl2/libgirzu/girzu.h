#pragma lib "libgirzu.a"

/* thread/process wait group, waitgroup.c */
typedef struct WaitGroup WaitGroup;
struct WaitGroup {
	Rendez;
	QLock;
	Ref;
};

void wginit(WaitGroup*, long);
void wgadd(WaitGroup*, long);
void wgdone(WaitGroup*);
void wgwait(WaitGroup*);

/* utilities, channel.c */
void eclose(Channel*);
void altnop(Alt*, int);