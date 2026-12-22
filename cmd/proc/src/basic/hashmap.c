#include <u.h>
#include <libc.h>

#include "hashmap.h"

#define NBUCKETS 16

typedef struct HashmapEntry HashmapEntry;

struct HashmapEntry {
	const void *key;
	void *value;
	u32int hash;

	HashmapEntry *next;
};

struct Hashmap {
	const HashOps *ops;
	u32int nbuckets;

	HashmapEntry **buckets;
};

static void jenkinshash(const void *k, uintptr len, u32int *h)
{
	u32int hash, i;
	const u8int *key;

	key = k;

	assert(key);
	assert(h);

	for(hash = i = 0; i < len; ++i){
		hash += key[i];
		hash += (hash << 10);
		hash ^= (hash >> 6);
	}
	hash += (hash << 3);
	hash ^= (hash >> 11);
	hash += (hash << 15);

	*h = hash;
}

static void
trivial_hash_func(const void *p, u32int *state)
{
	jenkinshash(&p, sizeof(p), state);
}

static int
trivial_compare_func(const void *a, const void *b)
{
	return a < b ? -1 : (a > b ? 1 : 0);
}

const HashOps trivial_hash_ops = {
	.hash = trivial_hash_func,
	.compare = trivial_compare_func,
};

static void
string_hash_func(const void *p, u32int *state)
{
	char *s = p;
	jenkinshash(s, strlen(s), state);
}

static int
string_compare_func(const void *a, const void *b)
{
	return strcmp(a, b);
}

const HashOps string_hash_ops = {
	.hash = string_hash_func,
	.compare = string_compare_func,
};

int
hashmap_ensure_allocated(Hashmap **hashmap, HashOps *ops)
{
	Hashmap *h;

	assert(hashmap);

	h = mallocz(sizeof(Hashmap), 1);
	if(h == nil)
		return -1;

	h->ops = ops ? ops : &trivial_hash_ops;
	h->nbuckets = NBUCKETS;
	h->buckets = mallocz(sizeof(HashmapEntry) * NBUCKETS, 1);
	if(h->buckets == nil){
		free(h);
		return -1;
	}

	*hashmap = h;
	return 0;
}

static u32int
hashmap_bucket(Hashmap *h, const void *key, u32int *outhash){
	u32int hash;

	h->ops->hash(key, &hash);

	*outhash = hash;

	return hash % h->nbuckets;
}

int
hashmap_put(Hashmap *h, const void *key, void *value)
{
	u32int bucket, hash;
	HashmapEntry *p, *entry;

	if(h == nil)
		return -1;

	bucket = hashmap_bucket(h, key, &hash);

	for(p = h->buckets[bucket]; p != nil; p = p->next){
		if(p->hash == hash)
			break;
	}

	/* entry existed */
	assert(p == nil);

	entry = mallocz(sizeof(HashmapEntry), 1);
	if(entry == nil)
		return -1;

	entry->key = key;
	entry->value = value;
	entry->hash = hash;
	entry->next = h->buckets[bucket];
	h->buckets[bucket] = entry;

	return 0;
}

void*
hashmap_get(Hashmap *h, const void *key)
{
	u32int bucket, hash;
	HashmapEntry *p;

	if(h == nil)
		return nil;

	bucket = hashmap_bucket(h, key, &hash);

	for(p = h->buckets[bucket]; p != nil; p = p->next){
		if(p->hash == hash)
			break;
	}

	if(p == nil)
		return nil;

	return p->value;
}

int
hashmap_delete(Hashmap *h, const void *key, void **value)
{
	u32int bucket, hash;
	HashmapEntry *p, **pp;

	if(h == nil)
		return -1;

	bucket = hashmap_bucket(h, key, &hash);

	for(pp = &h->buckets[bucket]; *pp != nil; pp = &(*pp)->next){
		if((*pp)->hash == hash)
			break;
	}

	if(*pp == nil)
		return -1;

	p = (*pp)->next;
	*value = (*pp)->value;
	*pp = p;

	return 0;
}
