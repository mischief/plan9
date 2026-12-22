typedef struct PlumbFS PlumbFS;

struct PlumbFS {
	Manager *m;
	Srv *fs;
	File *root;
	File *ctldir;
	File *ctl;

	Hashmap *mreqs;
};

PlumbFS *plumbfscreate(Manager *m);
void plumbfsstart(PlumbFS *p);
