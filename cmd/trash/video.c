#include <u.h>
#include <libc.h>
#include <draw.h>
#include <memdraw.h>
#include <thread.h>
#include <mouse.h>
#include <keyboard.h>

enum {
	WIDTH = 512,
	HEIGHT = 512,

	FPS = 15,
};

Memimage *colors[256];

Rectangle rect;
Memimage *membuffer;
Image *buffer;

Mousectl *mouse;
Keyboardctl *keyboard;
Channel *timer;

float fps;
ulong frame;

static void
calcfps(vlong ns)
{
	int i, x;
	float dt;

	static vlong ot, oldfps[32];

	dt = (ns - ot)/1000000000.0;
	ot = ns;
	oldfps[frame++ % nelem(oldfps)] = 1.0 / dt;

	fps = 0;

	x = frame;
	if(x >= nelem(oldfps))
		x = nelem(oldfps);

	for(i = 0; i < x; i++)
		fps += oldfps[i];

	fps /= nelem(oldfps);	
}

static void
initcolors(void)
{
	int i;

	for(i = 0; i < 256; i++){
		colors[i] = allocmemimage(Rect(0, 0, 1, 1), screen->chan);
		if(colors[i] == nil)
			sysfatal("allocimage: %r");
		memfillcolor(colors[i], cmap2rgba(i));
		colors[i]->flags |= Frepl;
		colors[i]->clipr = Rect(-0x3FFFFFF, -0x3FFFFFF, 0x3FFFFFF, 0x3FFFFFF);
	}
}

static void
timerproc(void *v)
{
	void **vv;
	char *tag;
	Channel *nsc;
	int ms;
	vlong ns;

	vv = v;
	tag = vv[0];
	nsc = vv[1];
	ms = (int)(uintptr)vv[2];

	free(v);

	threadsetname("timerproc #%s %d", tag, ms);
	free(tag);

	for(;;){
		if(sleep(ms) < 0){
			chanclose(nsc);
			threadexits(nil);
		}

		ns = nsec();
		send(nsc, &ns);
	}
}

Channel*
timerchan(int ms, char *tag)
{
	void **v;
	Channel *ns;

	v = mallocz(sizeof(void*)*3, 1);
	if(v == nil)
		sysfatal("mallocz: %r");

	ns = chancreate(sizeof(vlong), 0);
	if(ns == nil)
		sysfatal("chancreate: %r");

	v[0] = strdup(tag);
	v[1] = ns;
	v[2] = (void*)ms;

	proccreate(timerproc, v, 8192);
	return ns;
}

static uchar flipbuf[200+(4*1366*768)];
static int nflipbuf;

static void
flip(void)
{
	int rv;

	nflipbuf = unloadmemimage(membuffer, rect, flipbuf, sizeof(flipbuf));
	rv = loadimage(buffer, rect, flipbuf, nflipbuf);

	assert(rv == nflipbuf);

	draw(screen, Rpt(screen->r.min, addpt(screen->r.min, Pt(WIDTH, HEIGHT))), buffer, nil, ZP);
}

static void
redraw(int new)
{
	int x, y;
	Rectangle r;
	char buf[16];

	if(new && getwindow(display, Refmesg) < 0)
		sysfatal("getwindow: %r");

	//draw(screen, screen->r, display->white, nil, ZP);

	calcfps(nsec());

	int off = frame % 256;
	int col;
	int block = 16;

	flip();

	if(1||frame % 10 == 0){
	for(y = 0; y < WIDTH/block; y++){
		for(x = 0; x < HEIGHT/block; x++){
			r = Rect(x*block, y*block, (x+1)*block, (y+1)*block);
			col = ((y*16)+x+off) % nelem(colors);
			//col = nrand(nelem(colors));
			memimagedraw(membuffer, r, colors[col], ZP, memopaque, ZP, SoverD);
		}
	}

	r = rectaddpt(screen->r, Pt(512+16, 512));
	draw(screen, Rpt(r.min, addpt(r.min, Pt(100, 20))), display->white, nil, ZP);
	snprint(buf, sizeof(buf), "FPS: %5.2f", fps);
	string(screen, r.min, display->black, ZP, font, buf);
	}

	flushimage(display, 1);
}

static void
usage(void)
{
	fprint(2, "usage: %s\n", argv0);
	threadexitsall("usage");
}

void
threadmain(int argc, char *argv[])
{
	Rune r;
	vlong ns;

	ARGBEGIN{
	default:
		usage();
	}ARGEND

	if(memimageinit() != 0)
		sysfatal("memimageinit: %r");

	if(initdraw(nil, nil, argv[0]) < 0){
		sysfatal("initdraw: %r");
	}

	initcolors();

	rect = Rect(0, 0, WIDTH, HEIGHT);
	membuffer = allocmemimage(rect, screen->chan);
	if(membuffer == nil)
		sysfatal("allocmemimage: %r");	

	buffer = allocimage(display, rect, screen->chan, 1, DBlack);
	if(buffer == nil)
		sysfatal("allocimage: %r");

	if((mouse = initmouse(nil, screen)) == nil)
		sysfatal("initmouse: %r");

	if((keyboard = initkeyboard(nil)) == nil)
		sysfatal("initkeyboard: %r");

	timer = timerchan(1000/FPS, "timer");

	redraw(0);

	enum { MOUSE, RESIZE, KEYBOARD, TIMER, END };
	Alt alts[] = {
	[MOUSE]		{ mouse->c,			&mouse->Mouse,	CHANRCV },
	[RESIZE]	{ mouse->resizec,	nil,			CHANRCV },
	[KEYBOARD]	{ keyboard->c,		&r,				CHANRCV },
	[TIMER]		{ timer,			&ns,			CHANRCV },
	[END]		{ nil,				nil,			CHANEND },
	};

	for(;;){
		switch(alt(alts)){
		case MOUSE:
			break;
		case RESIZE:
			redraw(1);
			break;
		case KEYBOARD:
			threadexitsall(nil);
		case TIMER:
			redraw(0);
			break;
		}
	}

	threadexitsall(nil);
}
