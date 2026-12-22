%{
#include <u.h>
#include <libc.h>
#include <bio.h>
#include <ctype.h>

#include "tis.h"

enum {
	EOF =	-1,
};

void yyerror(char *, ...);

typedef struct Label Label;
struct Label
{
	char name[32];
	Reg pc;
};

Label labels[32];
int nlabels;

uint parsepc;
T21 *curmach;
int line;

static Reg Z;

static Op*
pushinst(uchar i, Reg a, Reg b)
{
	Op op;

	op = tis_op(i, a, b);

	if(parsepc >= nelem(curmach->mem))
		yyerror("too many instructions");

	curmach->mem[parsepc] = op;
	curmach->nop++;
	parsepc++;
	return &curmach->mem[parsepc-1];
}

Label*
looklabel(char *s)
{
	int i;
	Label *l;

	for(i = 0; i < nlabels; i++){
			l = &labels[i];
			if(strcmp(l->name, s) == 0)
				return l;
	}

	return nil;
}

%}

%union
{
	Label *l;
	Reg n;
	char target[32];
}

%token <n> NUM
%token <l> LABEL
%token <target> TARGET
%token LNOP LMOV LSWP LSAV LADD LSUB LNEG
%token <n> LJMP LJEZ LJNZ LJGZ LJLZ LJRO
%token <n> LACC LBAK LNIL LLEFT LRIGHT LUP LDOWN
%type <n> regimm regreg reg
%type <n> jmp

%%
start:
| start line

line:
	LABEL
|	inst

inst:
	LNOP	{ pushinst(I_NOP, Z, Z); }
|	LMOV	regimm ',' regreg { pushinst(I_MOV, $2, $4); }
|	LSWP	{ pushinst(I_SWP, Z, Z); }
|	LSAV	{ pushinst(I_SAV, Z, Z); }
|	LADD regimm	{ pushinst(I_ADD, $2, Z); }
|	LSUB regimm	{ pushinst(I_SUB, $2, Z); }
|	LNEG	{ pushinst(I_NEG, Z, Z); }
|	jmp TARGET
	{
		Op *op = pushinst($1.imm, Z, Z);
		strcpy(op->label, $2);
	}
|	LJRO regimm { pushinst(I_JRO, $2, Z); }

jmp:
	LJMP
|	LJEZ
|	LJNZ
|	LJGZ
|	LJLZ

regimm:
	NUM
|	regreg

regreg:
	reg { $$.isreg = 1; $$.imm = $1.imm; }

reg:
	LACC
|	LBAK
|	LNIL
|	LLEFT
|	LRIGHT
|	LUP
|	LDOWN

%%

Biobuf *tisinput;

static int
fixjmp(T21 *m)
{
	int i;
	Op *op;
	Label *l;

	for(i = 0; i < m->nop; i++){
		op = &m->mem[i];
		if(op->label[0] == 0)
			continue;

		l = looklabel(op->label);
		if(l == nil){
			yyerror("unknown label '%s'", op->label);
			return -1;
		}

		op->a = l->pc;
	}

	return 0;
}

int
tis_parse(T21 *m, Biobuf *in)
{
	line = 1;
	parsepc = 0;
	nlabels = 0;
	m->nop = 0;

	tisinput = in;
	curmach = m;

	extern int yyparse(void);

	if(yyparse() != 0)
		return -1;

	return fixjmp(m);
}

static int
getc(void)
{
	return Bgetc(tisinput);
}

static void
ungetc(int c)
{
	(void)c;

	Bungetc(tisinput);
}

static void
eatnl(void)
{
	for(;;){
		switch(getc()){
		case '\n':
			line++;
		case EOF:
			return;
		}
	}
}

static int
num(char c)
{
	char buf[32];
	char *p = buf;

	*p++ = c;

	for(;;){
		c = getc();
		if(!isdigit(c)){
			ungetc(c);
			*p = 0;
			yylval.n.isreg = 0;
			yylval.n.imm = atoi(buf);
			return NUM;
		}
		*p++ = c;
	}	
}

static struct
{
	char *name;
	int type;
	int imm;
} itab[] = {
	"NOP", LNOP, 0,
	"MOV", LMOV, 0,
	"SWP", LSWP, 0,
	"SAV", LSAV, 0,
	"ADD", LADD, 0,
	"SUB", LSUB, 0,
	"NEG", LNEG, 0,
	"JMP", LJMP, I_JMP,
	"JEZ", LJEZ, I_JEZ,
	"JNZ", LJNZ, I_JNZ,
	"JGZ", LJGZ, I_JGZ,
	"JLZ", LJLZ, I_JLZ,
	"JRO", LJRO, I_JRO,

	"ACC",		LACC,	R_ACC,
	"BAK",		LBAK,	R_BAK,
	"NIL",		LNIL,	R_NIL,
	"LEFT",		LLEFT,	R_LEFT,
	"RIGHT", 	LRIGHT,	R_RIGHT,
	"UP",		LUP,	R_UP,
	"DOWN",		LDOWN,	R_DOWN,
};

static int
word(char c)
{
	char buf[32];
	char *p;
	Label *l;
	int i;

	p = buf;
	*p++ = c;

	for(;;){
		c = getc();
		if(!isupper(c)){
			*p = 0;
			if(c == ':'){
				if(looklabel(buf) != nil)
					yyerror("duplicate label '%s'", buf);

				if(nlabels >= nelem(labels))
					abort();
				l = &labels[nlabels++];
				snprint(l->name, sizeof(l->name), "%s", buf);
				l->pc.imm = parsepc;
				yylval.l = l;
				return LABEL;
			}
			ungetc(c);

			for(i = 0; i < nelem(itab); i++){
				if(strcmp(itab[i].name, buf) == 0){
					yylval.n.imm = itab[i].imm;
					return itab[i].type;
				}
			}

			snprint(yylval.target, sizeof(yylval.target), "%s", buf);
			return TARGET;
		}

		*p++ = c;
	}
}

int
yylex(void)
{
	int c;

loop:
	c = getc();
	switch(c){
	case EOF:
		return EOF;
	case '#':
		eatnl();
		goto loop;
	case ' ':
	case '\t':
		goto loop;
	case '\n':
		line++;
		goto loop;
	case ',':
		return ',';
	default:
		if(c == '-' || isdigit(c))
			return num(c);
		return word(c);
	}
}

void
yyerror(char *fmt, ...)
{
	char buf[128];
	va_list arg;

	va_start(arg, fmt);
	vseprint(buf, buf+sizeof(buf), fmt, arg);
	va_end(arg);

	sysfatal("line %d: %s", line, buf);
}
