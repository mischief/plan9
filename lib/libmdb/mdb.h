typedef struct MDB MDB;

#pragma incomplete MDB

MDB* mdb_open(char *path);
int mdb_close(MDB *db);
