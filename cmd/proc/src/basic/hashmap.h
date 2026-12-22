typedef struct Hashmap Hashmap;

#pragma incomplete Hashmap;

typedef void (*HashFunc)(const void *p, u32int *state);
typedef int (*CompareFunc)(const void *a, const void *b);

typedef struct HashOps HashOps;

struct HashOps {
        HashFunc hash;
        CompareFunc compare;
};

/* number -> void* */
extern HashOps trivial_hash_ops;
/* char* -> void* */
extern HashOps string_hash_ops;

int		hashmap_ensure_allocated(Hashmap **hashmap, HashOps *ops);
int		hashmap_put(Hashmap *h, const void *key, void *value);
void*	hashmap_get(Hashmap *h, const void *key);
int		hashmap_delete(Hashmap *h, const void *key, void **value);
