#include <u.h>
#include <libc.h>

#include "mdb.h"
#include "impl.h"

/* 0 == retry, -1 == abort */
int
mdb_error_oom(MDB *db)
{
	USED(db);

	sysfatal("mdb: out of memory");
	return -1;
}

/* 0 == retry, -1 == abort */
int
mdb_error_io(MDB *db)
{
	USED(db);

	sysfatal("mdb: i/o error");
	return -1;
}

/* cannot return */
void
mdb_error_corrupt(MDB *db)
{
	USED(db);

	abort();
	sysfatal("mdb: database is corrupt");
}
