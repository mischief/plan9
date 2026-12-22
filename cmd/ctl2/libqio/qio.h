#pragma lib "libqio.a"

/*
 *  IO queues from /sys/src/9/qio.c
 */

#define QDEBUG if(0)

/* block.c */

/* flag values */
enum
{
	BINTR	=	(1<<0),
	BFREE	=	(1<<1),
	Bipck	=	(1<<2),		/* ip checksum */
	Budpck	=	(1<<3),		/* udp checksum */
	Btcpck	=	(1<<4),		/* tcp checksum */
	Bpktck	=	(1<<5),		/* packet checksum */
};

typedef struct Block Block;
struct Block
{
	Block*	next;
	Block*	list;
	uchar*	rp;			/* first unconsumed byte */
	uchar*	wp;			/* first empty byte */
	uchar*	lim;			/* 1 past the end of the buffer */
	uchar*	base;			/* start of the buffer */
	void	(*free)(Block*);
	ushort	flag;
	ushort	checksum;		/* IP checksum of complete packet (minus media header) */
};

#define BLEN(s)		((s)->wp - (s)->rp)
#define BALLOC(s)	((s)->lim - (s)->base)

Block*	allocb(int);
int		blocklen(Block*);
int		blockalloclen(Block*);
void	checkb(Block*, char*);
Block*	concatblock(Block*);
Block*	copyblock(Block*, int);
void	freeb(Block*);
void	freeblist(Block*);
Block*	packblock(Block*);
Block*	padblock(Block*, int);
int		pullblock(Block**, int);
Block*	pullupblock(Block*, int);
long	readblist(Block*, uchar*, long, ulong);
Block*	trimblock(Block*, int, int);

/* queue.c */
typedef struct Queue Queue;
#pragma incomplete Queue

/* queue state bits,  Qmsg, Qcoalesce, and Qkick can be set in qopen */
enum
{
	/* Queue.state */
	Qstarve		= (1<<0),	/* consumer starved */
	Qmsg		= (1<<1),	/* message stream */
	Qclosed		= (1<<2),	/* queue has been closed/hungup */
	Qflow		= (1<<3),	/* producer flow controlled */
	Qcoalesce	= (1<<4),	/* coallesce packets on read */
	Qkick		= (1<<5),	/* always call the kick routine after qwrite */
};

Queue*	qopen(int, int, void (*)(void*), void*);
Queue*	qbypass(void (*)(void*, Block*), void*);
int		qaddlist(Queue*, Block*);
Block*	qremove(Queue*);
void	qputback(Queue*, Block*);
Block*	qbread(Queue*, int);
long	qread(Queue*, void*, int);
long	qbwrite(Queue*, Block*);
int		qwrite(Queue*, void*, int);
void	qfree(Queue*);
void	qclose(Queue*);
void	qhangup(Queue*, char*);
int		qisclosed(Queue*);
void	qreopen(Queue*);
int		qlen(Queue*);
int		qwindow(Queue*);
int		qcanread(Queue*);
void	qsetlimit(Queue*, int);
void	qnoblock(Queue*, int);
void	qflush(Queue*);
int		qfull(Queue*);
