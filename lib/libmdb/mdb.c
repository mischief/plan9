#include <u.h>
#include <libc.h>

#include "mdb.h"
#include "impl.h"

int
mdb_keycmp(void *a, void *b)
{
	int i;
	u8int len, va, vb;
	Key *ka, *kb;

	ka = a;
	kb = b;

	len = ka->len;
	if(kb->len < len)
		len = kb->len;

	for(i = 0; i < len; i++){
		va = ka->data[i];
		vb = kb->data[i];

		if(va < vb)
			return -1;

		if(va > vb)
			return +1;
	}

	if(ka->len < kb->len)
		return -1;

	if(ka->len > kb->len)
		return +1;

	return 0;
}

void
mdb_syncmeta(MDB *db)
{
	Page *p;

	p = mdb_getpage(db);
	p->id = 0;
	p->type = T_META;
	p->meta = db->meta;

	mdb_writepage(db, p);
}

int
mdb_close(MDB *db)
{
	Page *p;

	mdb_syncmeta(db);

	if(mdb_sync(db) < 0)
		return -1;

	while(db->pool != nil){
		p = db->pool;
		db->pool = p->next;
		free(p);
	}

	close(db->fd);
	db->fd = -1;
	free(db);
	return 0;
}

static int
mdb_init(MDB *db)
{
	int rv;
	Dir *d;
	Page *p;
	Meta *meta;
	Freelist *fl;

	d = dirfstat(db->fd);
	if(d == nil)
		return -1;

	if(d->length != 0){
		free(d);
		werrstr("tried to init nonzero-length db");
		return -1;
	}

	nulldir(d);
	d->length = 3 * BLOCK;
	rv = dirfwstat(db->fd, d);
	free(d);
	if(rv < 0)
		return -1;

	db->size = 3;

	p = mdb_getpage(db);
	p->type = T_META;
	p->id = 0;

	meta = &p->meta;
	meta->magic = MAGIC;
	meta->freelist = 1;
	meta->root = 2;
	meta->pgid = 3;

	mdb_writepage(db, p);

	p = mdb_getpage(db);
	p->type = T_FREELIST;
	p->id = 1;

	fl = &p->free;
	memset(fl, 0, sizeof(*fl));

	mdb_writepage(db, p);

	/* create b tree root */
	p = mdb_getpage(db);
	p->type = T_LEAF;
	p->id = 2;
	p->leaf.n = 0;
	p->leaf.next = 0;

	mdb_writepage(db, p);

	return mdb_sync(db);
}

MDB*
mdb_open(char *path)
{
	int fd, new, rv;
	Dir *d;
	MDB *db;
	Page *p;

	new = 0;

	/* open or create database file */
	fd = open(path, ORDWR|OCEXEC);
	if(fd < 0){
		fd = create(path, ORDWR|OCEXEC, DMEXCL|0600);
		if(fd < 0)
			return nil;

		new = 1;
	}

	db = mallocz(sizeof(*db), 1);
	if(db == nil){
		close(fd);
		return nil;
	}

	/* ascertain db size */
	d = dirfstat(fd);
	if(d == nil){
		free(db);
		close(fd);
		return nil;
	}

	db->size = d->length / BLOCK;

	free(d);

	db->fd = fd;

	if(mdb_initpool(db) < 0){
		mdb_close(db);
		return nil;
	}

	/* init new db if just created */
	if(new){
		rv = mdb_init(db);
		if(rv < 0){
			mdb_close(db);
			return nil;
		}
	}

	/* load meta page */
	p = mdb_readpage(db, 0, T_META);
	db->meta = p->meta;
	mdb_putpage(db, p);

	fprint(2, "mdb_open: magic=%uX freelist=%ud pgid=%ud\n",
		db->meta.magic, db->meta.freelist, db->meta.pgid);

	return db;
}

uchar*
mdb_get(MDB *db, uchar *key, int klen, int *rlen)
{
	uchar *v;
	KeyPair kp;

	assert(klen <= sizeof(kp.key.data));

	kp.key.len = klen;
	memcpy(kp.key.data, key, klen);

	if(mdb_tree_search(db, &kp) < 0){
		fprint(2, "mdb_get: key %.*s not found\n", klen, (char*)key);
		return nil;
	}

	fprint(2, "mdb_get: key %.*s found at page=%ud\n", klen, (char*)key, kp.pid);

	v = mdb_calloc(db, 1, kp.length);

	mdb_value_read(db, kp.pid, v, kp.length);

	*rlen = kp.length;

	return v;
}

int
mdb_put(MDB *db, uchar *key, int klen, uchar *value, int vlen)
{
	u32int vpid;
	KeyPair kp;

	if(klen < 0 || klen > KEYSIZE || vlen < 0)
		return -1;

	vpid = mdb_value_write(db, value, vlen);

	kp.key.len = klen;
	memcpy(kp.key.data, key, klen);
	kp.pid = vpid;
	kp.length = vlen;

	fprint(2, "mdb_put: key %.*s written to page=%ud\n", klen, (char*)key, kp.pid);

	if(mdb_tree_insert(db, &kp) < 0)
		return -1;

	return mdb_sync(db);
}
