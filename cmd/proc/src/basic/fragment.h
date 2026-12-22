typedef struct Fragment Fragment;

#pragma incomplete Fragment

int fragment_open(const char *path, Fragment **frag);
void fragment_close(Fragment *frag);
char* fragment_get_key(Fragment *frag, const char *section, const char *key);
ulong fragment_mtime(Fragment *frag);
