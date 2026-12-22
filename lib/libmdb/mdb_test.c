#include <u.h>
#include <libc.h>
#include <pool.h>

#include "mdb.h"
#include "impl.h"

static char dbname[128];
static MDB *db;

static void
opendb(void)
{
	/* linux mktemp needs 6 X */
	strcpy(dbname, "/tmp/testXXXXXX");
	mktemp(dbname);
	strcat(dbname, ".db");

	db = mdb_open(dbname);
	if(db == nil)
		sysfatal("mdb_open: %s: %r", dbname);
}

static void
closedb(void)
{
	if(mdb_close(db) < 0)
		sysfatal("mdb_close: %s: %r", dbname);
}

static struct {
	u8int alen;
	char *a;
	u8int blen;
	char *b;
	int rv;
} keycases[] = {
	{ 0, nil, 0, nil, 0 },
	{ 1, "a", 1, "a", 0 },
	{ 1, "a", 1, "b", -1},
	{ 1, "b", 1, "a", 1},
	{ 2, "bb", 1, "a", 1},
	{ 2, "aa", 1, "b", -1},
};

static void
test_keycmp(void)
{
	int i, rv;
	Key a, b;

	for(i = 0; i < nelem(keycases); i++){
		a.len = keycases[i].alen;
		memcpy(a.data, keycases[i].a, a.len);
		b.len = keycases[i].blen;
		memcpy(b.data, keycases[i].b, b.len);

		rv = mdb_keycmp(&a, &b);
		if(rv != keycases[i].rv)
			sysfatal("keycmp: case %d: expected %d got %d", i, keycases[i].rv, rv);
	}
}

static void
test_sizes(void)
{
	int i, sz;
	uchar block[BLOCK];
	Page p;

	print("RBLOCK=%d\n", RBLOCK);
	print("sizeof(Meta)=%d\n", sizeof(Meta));
	print("sizeof(Freelist)=%d\n", sizeof(Freelist));
	print("sizeof(Branch)=%d\n", sizeof(Branch));
	print("sizeof(Key)=%d\n", sizeof(Key));
	print("sizeof(KeyPair)=%d\n", sizeof(KeyPair));
	print("sizeof(Leaf)=%d\n", sizeof(Leaf));
	print("sizeof(Data)=%d\n", sizeof(Data));

	p.type = T_META;
	sz = mdb_pack(nil, &p, block);
	print("packed meta size: %d\n", sz);
	assert(sz <= BLOCK);

	p.type = T_FREELIST;
	p.free.count = FREESIZE;
	sz = mdb_pack(nil, &p, block);
	print("packed freelist size: %d\n", sz);
	assert(sz <= BLOCK);

	p.type = T_BRANCH;
	p.branch.n = KEYSPERBRANCH;
	for(i = 0; i < KEYSPERBRANCH; i++)
		p.branch.keys[i].len = KEYSIZE;
	sz = mdb_pack(nil, &p, block);
	print("packed branch size: %d\n", sz);
	assert(sz <= BLOCK);

	p.type = T_LEAF;
	p.leaf.n = KEYSPERLEAF;
	for(i = 0; i < KEYSPERLEAF; i++)
		p.leaf.keypairs[i].key.len = KEYSIZE;
	sz = mdb_pack(nil, &p, block);
	print("packed leaf size: %d\n", sz);
	assert(sz <= BLOCK);

	p.type = T_DATA;
	p.data.length = DATASIZE;
	sz = mdb_pack(nil, &p, block);
	print("packed data size: %d\n", sz);
	assert(sz <= BLOCK);
}

static void
test_valueio(void)
{
	int i, n;
	u8int corpus[DATASIZE*32], readback[DATASIZE*32];
	u32int pid;

	for(i = 0; i < sizeof(corpus); i++)
		corpus[i] = i & 0xFF;

	opendb();

	for(i = 0; i < 100; i++){
		n = nrand(sizeof(corpus)-1)+1;
		pid = mdb_value_write(db, corpus, n);

		/* XXX: sync in between writes */
		if(0 && mdb_sync(db) < 0)
			sysfatal("mdb_sync: %r");
	
		mdb_value_read(db, pid, readback, n);
	
		if(memcmp(corpus, readback, n) != 0)
			sysfatal("read back incorrect value");
	
		mdb_value_delete(db, pid);
	}

	closedb();
}

static Leaf leaf_search_input = {
	.n = 3,
	.next = 0,
	.keypairs = {
		{
			.key = {.len=4, .data="aaaa" },
			.pid = 0,
			.length = 0,
		},
		{
			.key = {.len=4, .data="bbbb" },
			.pid = 1,
			.length = 0,
		},
		{
			.key = {.len=4, .data="cccc" },
			.pid = 2,
			.length = 0,
		},
	},
};

static void
test_leaf_search(void)
{
	u32int i;
	Leaf *leaf;
	KeyPair *kp;

	leaf = &leaf_search_input;

	fprint(2, "leaf_search:\n");

	for(i = 0; i < leaf->n; i++){
		kp = mdb_search_leaf(leaf, &leaf->keypairs[i].key);
		if(kp == nil)
			sysfatal("mdb_search_leaf: case %d: entry not found", i);
		if(kp->pid != i)
			sysfatal("mdb_search_leaf: case %d: expected index %ud, got %ud",
				i, i, kp->pid);
	}
}

static void
test_putget(void)
{
	int rv;
	uchar *k, *v;
	int klen, vlen;

	k = (uchar*)"ponies";
	klen = strlen("ponies");

	opendb();

	v = mdb_get(db, (uchar*)k, klen, &vlen);
	assert(v == nil);

	v = (uchar*)"42";
	vlen = 2;

	rv = mdb_put(db, (uchar*)k, klen, (uchar*)v, vlen);
	assert(rv == 0);

	v = mdb_get(db, (uchar*)k, klen, &vlen);
	assert(v != nil);

	closedb();
}

static void
test_tree_insert_leaf_nonfull(void)
{
	int rv;

	Leaf leaf = {
		.n = 2,
		.next = 0,
		.keypairs = {
			{.key = {.len = 4, .data = "aaaa" }, .pid = 0, .length = 0 },
			{.key = {.len = 4, .data = "cccc" }, .pid = 0, .length = 0 },
		},
	};

	KeyPair kp = {.key = {.len = 4, .data = "bbbb" }, .pid = 0, .length = 0};

	mdb_tree_insert_leaf_nonfull(&leaf, &kp);

	assert(leaf.n == 3);

	rv = memcmp(leaf.keypairs[0].key.data, "aaaa", 4);
	assert(rv == 0);
	rv = memcmp(leaf.keypairs[1].key.data, "bbbb", 4);
	assert(rv == 0);
	rv = memcmp(leaf.keypairs[2].key.data, "cccc", 4);
	assert(rv == 0);
}

static void
test_insert_many(void)
{
	int i, rv, vlen;
	char key[128];
	char value[8000], *v;

	opendb();

	for(i = 0; i < 200; i++){
		snprint(key, sizeof(key), "a_string_key_index_%03.3d", i);
		memset(value, '0'+((i%10) & 15), sizeof(value));

		rv = mdb_put(db, (uchar*)key, strlen(key), (uchar*)value, sizeof(value));
		if(rv != 0)
			sysfatal("failed to put test %d key '%s'", i, key);

		v = (char*)mdb_get(db, (uchar*)key, strlen(key), &vlen);
		if(v == nil)
			sysfatal("failed to get test %d key '%s'", i, key);
		free(v);
	}

	closedb();
}

static void
test_cache(void)
{
	Page *p;

	opendb();

	p = mdb_readpage(db, 1, T_FREELIST);
	mdb_writepage(db, p);

	p = mdb_readpage(db, 1, T_FREELIST);
	mdb_writepage(db, p);

	p = mdb_readpage(db, 1, T_FREELIST);
	mdb_writepage(db, p);

	closedb();
}

void
main(int argc, char *argv[])
{
	ARGBEGIN{
	}ARGEND

	mainmem->flags = POOL_PARANOIA|POOL_ANTAGONISM|POOL_NOREUSE;

	srand(truerand());

/*
	test_sizes();
	test_keycmp();
	test_leaf_search();
	test_putget();
	test_tree_insert_leaf_nonfull();
	test_cache();
*/
	test_insert_many();
	exits(nil);
	test_valueio();

	exits(nil);
}
