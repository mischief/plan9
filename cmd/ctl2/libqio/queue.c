#include <u.h>
#include <libc.h>
#include <thread.h>

#include "qio.h"

typedef struct Queue	Queue;

struct Queue
{
	QLock;
	Rendez;

	Block*	bfirst;		/* buffer */
	Block*	blast;

	int	len;		/* bytes allocated to queue */
	int	dlen;		/* data bytes in queue */
	int	limit;		/* max bytes in queue */
	int	inilim;		/* initial limit */
	int	state;
	int	noblock;	/* true if writes return immediately when q full */
	int	eof;		/* number of eofs read by user */

	void	(*kick)(void*);	/* restart output */
	void	(*bypass)(void*, Block*);	/* bypass queue altogether */
	void*	arg;		/* argument to kick */

	char	err[ERRMAX];
};

enum
{
	Maxatomic	= 64*1024,
};

uint qiomaxatomic = Maxatomic;
static char Ehungup[] = "i/o hangup";

static int qinterrupt(Queue*);

/*
 *  called by non-interrupt code
 */
Queue*
qopen(int limit, int msg, void (*kick)(void*), void *arg)
{
	Queue *q;

	q = mallocz(sizeof(Queue), 1);
	if(q == nil)
		return nil;

	q->limit = q->inilim = limit;
	q->kick = kick;
	q->arg = arg;
	q->state = msg;

	q->state |= Qstarve;
	q->eof = 0;
	q->noblock = 0;

	q->l = q;

	return q;
}

/* open a queue to be bypassed */
Queue*
qbypass(void (*bypass)(void*, Block*), void *arg)
{
	Queue *q;

	q = mallocz(sizeof(Queue), 1);
	if(q == nil)
		return nil;

	q->limit = 0;
	q->arg = arg;
	q->bypass = bypass;
	q->state = 0;

	return q;
}

static int
notempty(Queue *q)
{
	return (q->state & Qclosed) || q->bfirst != nil;
}

/*
 *  wait for the queue to be non-empty or closed.
 *  called with q qlocked.
 */
static int
qwait(Queue *q)
{
	/* wait for data */
	for(;;){
		if(q->bfirst != nil)
			break;

		if(q->state & Qclosed){
			if(++q->eof > 3)
				return -1;
			if(*q->err && strcmp(q->err, Ehungup) != 0)
				return -1;
			return 0;
		}

		q->state |= Qstarve;	/* flag requesting producer to wake me */
		while(notempty(q) == 0){
			rsleep(q);
			QDEBUG print("qwait wakeup\n");
		}
	}
	return 1;
}

/*
 * add a block list to a queue, return bytes added
 */
int
qaddlist(Queue *q, Block *b)
{
	int len, dlen;

	QDEBUG checkb(b, "qaddlist 1");

	/* queue the block */
	if(q->bfirst != nil)
		q->blast->next = b;
	else
		q->bfirst = b;

	len = BALLOC(b);
	dlen = BLEN(b);
	while(b->next != nil){
		b = b->next;
		QDEBUG checkb(b, "qaddlist 2");

		len += BALLOC(b);
		dlen += BLEN(b);
	}
	q->blast = b;
	q->len += len;
	q->dlen += dlen;
	return dlen;
}

/*
 *  called with q qlocked
 */
Block*
qremove(Queue *q)
{
	Block *b;

	b = q->bfirst;
	if(b == nil)
		return nil;
	QDEBUG checkb(b, "qremove");
	q->bfirst = b->next;
	b->next = nil;
	q->dlen -= BLEN(b);
	q->len -= BALLOC(b);
	return b;
}

/*
 *  put a block back to the front of the queue
 *  called with q qlocked
 */
void
qputback(Queue *q, Block *b)
{
	b->next = q->bfirst;
	if(q->bfirst == nil)
		q->blast = b;
	q->bfirst = b;
	q->len += BALLOC(b);
	q->dlen += BLEN(b);
}

/*
 *  cut off n bytes from the end of *h. return a new
 *  block with the tail and change *h to refer to the
 *  head.
 */
static Block*
splitblock(Block **h, int n)
{
	Block *a, *b;
	int m;

	a = *h;
	m = BLEN(a) - n;
	if(m < n){
		b = allocb(m);
		if(b == nil)
			sysfatal("splitblock: no Block memory");
		setmalloctag(b, getcallerpc(&n));
		memmove(b->wp, a->rp, m);
		b->wp += m;
		a->rp += m;
		*h = b;
		return a;
	} else {
		b = allocb(n);
		if(b == nil)
			sysfatal("splitblock: no Block memory");
		setmalloctag(b, getcallerpc(&n));
		a->wp -= n;
		memmove(b->wp, a->wp, n);
		b->wp += n;
		return b;
	}
}

/*
 *  flow control, get producer going again
 *  called with q qlocked
 */
static void
qwakeup_iunlock(Queue *q)
{
	int dowakeup = 0;

	/* if writer flow controlled, restart */
	if((q->state & Qflow) && q->len < q->limit/2){
		q->state &= ~Qflow;
		dowakeup = 1;
	}

	qunlock(q);

	/* wakeup flow controlled writers */
	if(dowakeup){
		if(q->kick != nil)
			q->kick(q->arg);
		qinterrupt(q);
	}
}

/*
 *  get next block from a queue (up to a limit)
 */
Block*
qbread(Queue *q, int len)
{
	Block *b;
	int n;

	qlock(q);
	switch(qwait(q)){
	case 0:
		/* queue closed */
		werrstr("%s", q->err);
		qunlock(q);
		return nil;
	case -1:
		/* multiple reads on a closed queue */
		werrstr("%s", q->err);
		qunlock(q);
		return nil;
	}

	/* if we get here, there's at least one block in the queue */
	b = qremove(q);
	n = BLEN(b);

	/* split block if it's too big and this is not a message queue */
	if(n > len){
		n -= len;
		if((q->state & Qmsg) == 0)
			qputback(q, splitblock(&b, n));
		else
			b->wp -= n;
	}

	/* restart producer */
	qwakeup_iunlock(q);

	return b;
}

/*
 *  read a queue.  if no data is queued, post a Block
 *  and wait on its Rendez.
 */
long
qread(Queue *q, void *vp, int len)
{
	Block *b, *first, **last;
	int m, n;

	qlock(q);
again:
	switch(qwait(q)){
	case 0:
		/* queue closed */
		werrstr("%s", q->err);
		qunlock(q);
		return 0;
	case -1:
		/* multiple reads on a closed queue */
		werrstr("%s", q->err);
		qunlock(q);
		return -1;
	}

	/* if we get here, there's at least one block in the queue */
	last = &first;
	if(q->state & Qcoalesce){
		/* when coalescing, 0 length blocks just go away */
		b = q->bfirst;
		m = BLEN(b);
		if(m <= 0){
			freeb(qremove(q));
			goto again;
		}

		/*  grab the first block plus as many
		 *  following blocks as will partially
		 *  fit in the read.
		 */
		n = 0;
		for(;;) {
			*last = qremove(q);
			n += m;
			if(n >= len || q->bfirst == nil)
				break;
			last = &b->next;
			b = q->bfirst;
			m = BLEN(b);
		}
	} else {
		first = qremove(q);
		n = BLEN(first);
	}

	/* split last block if it's too big and this is not a message queue */
	if(n > len && (q->state & Qmsg) == 0)
		qputback(q, splitblock(last, n - len));

	/* restart producer */
	qwakeup_iunlock(q);

	n = readblist(first, vp, len, 0);
	freeblist(first);

	return n;
}

static int
qnotfull(void *a)
{
	Queue *q = a;

	return q->len < q->limit || (q->state & Qclosed);
}

/*
 *  flow control, wait for queue to get below the limit
 */
static void
qflow(Queue *q)
{
	qlock(q);
	for(;;){
		if(q->noblock || qnotfull(q))
			break;

		q->state |= Qflow;
		while(qnotfull(q) == 0)
			rsleep(q);
	}
	qunlock(q);
}

/*
 *  add a block to a queue obeying flow control
 */
long
qbwrite(Queue *q, Block *b)
{
	int len, dowakeup;

	if(q->bypass != nil){
		len = blocklen(b);
		(*q->bypass)(q->arg, b);
		return len;
	}

	dowakeup = 0;
	qlock(q);

	/* give up if the queue is closed */
	if(q->state & Qclosed){
		qunlock(q);
		return -1;
	}

	/* don't queue over the limit */
	if(q->len >= q->limit && q->noblock){
		qunlock(q);
		len = blocklen(b);
		freeblist(b);
		return len;
	}

	len = qaddlist(q, b);

	/* make sure other end gets awakened */
	if(q->state & Qstarve){
		q->state &= ~Qstarve;
		dowakeup = 1;
	}
	qunlock(q);

	/*  get output going again */
	if(q->kick != nil && (dowakeup || (q->state&Qkick)))
		q->kick(q->arg);

	/* wakeup anyone consuming at the other end */
	if(dowakeup)
		qinterrupt(q);

	/*
	 *  flow control, before allowing the process to continue and
	 *  queue more. We do this here so that postnote can only
	 *  interrupt us after the data has been queued.  This means that
	 *  things like 9p flushes and ssl messages will not be disrupted
	 *  by software interrupts.
	 */
	qflow(q);

	return len;
}

/*
 *  write to a queue.  only Maxatomic bytes at a time is atomic.
 */
int
qwrite(Queue *q, void *vp, int len)
{
	int n, sofar;
	long r;
	Block *b;
	uchar *p = vp;

	//QDEBUG if(!islo())
	//	print("qwrite hi %#p\n", getcallerpc(&q));

	/* stop queue bloat before allocating blocks */
	if(q->len/2 >= q->limit && q->noblock == 0 && q->bypass == nil){
		qflow(q);
	}

	sofar = 0;
	do {
		n = len-sofar;
		if(n > Maxatomic)
			n = Maxatomic;

		b = allocb(n);
		setmalloctag(b, getcallerpc(&q));
		memmove(b->wp, p+sofar, n);
		b->wp += n;

		/* TODO(mischief): errstr? */
		r = qbwrite(q, b);
		if(r == -1)
			return -1;

		sofar += n;
	} while(sofar < len && (q->state & Qmsg) == 0);

	return len;
}

/*
 *  be extremely careful when calling this,
 *  as there is no reference accounting
 */
void
qfree(Queue *q)
{
	qclose(q);
	free(q);
}

/*
 *  Mark a queue as closed.  No further IO is permitted.
 *  All blocks are released.
 */
void
qclose(Queue *q)
{
	Block *bfirst;

	if(q == nil)
		return;

	/* mark it */
	qlock(q);
	q->state |= Qclosed;
	q->state &= ~(Qflow|Qstarve);
	strncpy(q->err, Ehungup, ERRMAX);
	bfirst = q->bfirst;
	q->bfirst = nil;
	q->len = 0;
	q->dlen = 0;
	q->noblock = 0;
	qunlock(q);

	/* free queued blocks */
	freeblist(bfirst);

	/* wake up readers/writers */
	qinterrupt(q);
}

/*
 *  Mark a queue as closed.  Wakeup any readers.  Don't remove queued
 *  blocks.
 */
void
qhangup(Queue *q, char *msg)
{
	/* mark it */
	qlock(q);
	q->state |= Qclosed;
	if(msg == nil || *msg == '\0')
		msg = Ehungup;
	strncpy(q->err, msg, ERRMAX);
	qunlock(q);

	/* wake up readers/writers */
	qinterrupt(q);
}

/*
 *  return non-zero if the q is hungup
 */
int
qisclosed(Queue *q)
{
	return q->state & Qclosed;
}

/*
 *  mark a queue as no longer hung up
 */
void
qreopen(Queue *q)
{
	qlock(q);
	q->state &= ~Qclosed;
	q->state |= Qstarve;
	q->eof = 0;
	q->limit = q->inilim;
	qunlock(q);
}

/*
 *  return bytes queued
 */
int
qlen(Queue *q)
{
	return q->dlen;
}

/*
 * return space remaining before flow control
 */
int
qwindow(Queue *q)
{
	int l;

	l = q->limit - q->len;
	if(l < 0)
		l = 0;
	return l;
}

/*
 *  return true if we can read without blocking
 */
int
qcanread(Queue *q)
{
	return q->bfirst != nil;
}

/*
 *  change queue limit
 */
void
qsetlimit(Queue *q, int limit)
{
	q->limit = limit;
}

/*
 *  set blocking/nonblocking
 */
void
qnoblock(Queue *q, int onoff)
{
	q->noblock = onoff;
}

/*
 *  flush the output queue
 */
void
qflush(Queue *q)
{
	Block *bfirst;

	/* mark it */
	qlock(q);
	bfirst = q->bfirst;
	q->bfirst = nil;
	q->len = 0;
	q->dlen = 0;
	qunlock(q);

	/* free queued blocks */
	freeblist(bfirst);

	/* wake up readers/writers */
	qinterrupt(q);
}

int
qfull(Queue *q)
{
	return q->state & Qflow;
}

static int
qinterrupt(Queue *q)
{
	int rv;

	/* wake up readers/writers */
	qlock(q);
	rv = rwakeupall(q);
	qunlock(q);

	return rv;
}
