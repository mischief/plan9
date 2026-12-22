#include <u.h>
#include <libc.h>

#include "mdb.h"
#include "impl.h"

/* delete value beginning at page headpid */
void
mdb_value_delete(MDB *db, u32int headpid)
{
	u32int pid, next;
	Page *p;

	for(pid = headpid; pid != 0; pid = next){
		p = mdb_readpage(db, pid, T_DATA);
		next = p->data.next;

		mdb_putpage(db, p);
		mdb_deallocate(db, pid);
	}
}

/* read value beginning at page headpid */
void
mdb_value_read(MDB *db, u32int headpid, u8int *buf, int size)
{
	u8int *bp;
	u32int pid;
	Page *p;

	bp = buf;
	pid = headpid;

	while(size > 0){
		p = mdb_readpage(db, pid, T_DATA);

		memcpy(bp, p->data.value, p->data.length);
		bp += p->data.length;
		size -= p->data.length;

		pid = p->data.next;
		mdb_putpage(db, p);

		if(pid != 0 && size == 0){
			/* value longer than expected */
			mdb_error_corrupt(db);
		} else if(pid == 0 && size > 0){
			/* value shorter than expected */
			mdb_error_corrupt(db);
		}
	}
}

/* write a value */
u32int
mdb_value_write(MDB *db, u8int *value, int vlen)
{
	int n;
	ulong i, blocks;
	u32int *pids, pid;
	u8int *vp;
	Page *p;

	assert(value != nil);
	assert(vlen > 0);

	blocks = (vlen+DATASIZE-1)/DATASIZE;
	vp = value;

	pids = mdb_calloc(db, blocks, sizeof(pid));

	for(i = 0; i < blocks; i++)
		pids[i] = mdb_allocate(db);

	for(i = 0; i < blocks; i++){
		p = mdb_getpage(db);
		p->id = pids[i];
		p->type = T_DATA;
		if(i < blocks-1)
			p->data.next = pids[i+1];
		else
			p->data.next = 0;

		n = (vlen > DATASIZE) ? DATASIZE : vlen;

		p->data.length = n;

		vlen -= n;
		memcpy(p->data.value, vp, n);
		vp += n;

		mdb_writepage(db, p);
	}

	pid = pids[0];
	free(pids);

	return pid;
}
