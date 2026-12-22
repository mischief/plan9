#include <u.h>
#include <libc.h>
#include <bio.h>

#include "tis.h"

static char *regnames[] = {
[R_ACC] "ACC",
[R_BAK] "BAK",
[R_NIL] "NIL",
[R_LEFT] "LEFT",
[R_RIGHT] "RIGHT",
[R_UP] "UP",
[R_DOWN] "DOWN",
};

int
tis_regfmt(Fmt *fmt)
{
	Reg r;

	r = va_arg(fmt->args, Reg);

	if(r.isreg){
		if(r.imm >= nelem(regnames))
			return fmtprint(fmt, "<unknown register %d>", r.imm);
		return fmtprint(fmt, "%s", regnames[r.imm]);
	}

	return fmtprint(fmt, "%#04hx", r.imm);
}

int
tis_instfmt(Fmt *fmt)
{
	Op op;

	op = va_arg(fmt->args, Op);
	switch(op.ins){
	case I_NOP:
		return fmtprint(fmt, "NOP");
	case I_MOV:
		return fmtprint(fmt, "MOV %µ %µ", op.a, op.b);
	case I_SWP:
		return fmtprint(fmt, "SWP");
	case I_SAV:
		return fmtprint(fmt, "SAV");
	case I_ADD:
		return fmtprint(fmt, "ADD %µ", op.a);
	case I_SUB:
		return fmtprint(fmt, "SUB %µ", op.a);
	case I_NEG:
		return fmtprint(fmt, "NEG");
	case I_JMP:
		return fmtprint(fmt, "JMP %µ", op.a);
	case I_JEZ:
		return fmtprint(fmt, "JEZ %µ", op.a);
	case I_JNZ:
		return fmtprint(fmt, "JNZ %µ", op.a);
	case I_JGZ:
		return fmtprint(fmt, "JGZ %µ", op.a);
	case I_JLZ:
		return fmtprint(fmt, "JLZ %µ", op.a);
	case I_JRO:
		return fmtprint(fmt, "JRO %µ", op.a);
	default:
		return fmtprint(fmt, "<unknown instruction %d>", op.ins);
	}
}

void
tis_init(void)
{
	fmtinstall(L'µ', tis_regfmt);
	fmtinstall('I', tis_instfmt);
}

static int
tis_readreg(T21 *m, int r, int *v)
{
	Port *p;

	switch(r){
	case R_ACC:
		*v = m->acc;
		break;
	case R_BAK:
		*v = m->bak;
		break;
	case R_NIL:
		*v = 0;
		break;
	case R_LEFT:
	case R_RIGHT:
	case R_UP:
	case R_DOWN:
		p = &m->ports[r - R_LEFT][P_DIR_IN];
		if(p->v == nil)
			return -1;

		*v = *p->v;
		p->v = nil;
		break;
	default: abort(); return 0;
	}

	return 0;
}

Op
tis_op(uchar o, Reg a, Reg b)
{
	Op op;

	memset(&op, 0, sizeof(op));
	op.ins = o;
	op.a = a;
	op.b = b;

	return op;
}

static Op
tis_fetch(T21 *m)
{
	int pc;
	if(m->pc >= nelem(m->mem))
		abort();

	pc = m->pc;
	m->pc = (m->pc + 1) % m->nop;

	return m->mem[pc];
}

static int
indir(T21 *m, Reg r, int *v)
{
	if(r.isreg)
		return tis_readreg(m, r.imm, v);

	*v = r.imm;
	return 0;
}

static int
portwrite(T21 *m, int port, int v)
{
	Port *p;

	p = &m->ports[port][P_DIR_OUT];
	if(p->v == nil)
		return -1;

	*p->v = v;
	p->v = nil;
	return 0;
}

void
tis_step(T21 *m)
{
	int acc;
	uint curpc;
	Op op;

	curpc = m->pc;
	op = tis_fetch(m);

	if(m->trace)
		fprint(2, "pc=%#02x acc=%#0.4hux bak=%#0.4hux %I\n", curpc, m->acc, m->bak, op);

	switch(op.ins){
	case I_NOP:
		break;
	case I_MOV:
		if(m->ptmp == nil && indir(m, op.a, &m->tmp) < 0){
			m->pc = curpc;
			break;
		}

		m->ptmp = &m->tmp;

		switch(op.b.imm){
		case R_ACC:
			m->acc = m->tmp;
			break;
		case R_NIL:
			break;
		case R_LEFT:
		case R_RIGHT:
		case R_UP:
		case R_DOWN:
			if(portwrite(m, op.b.imm - R_LEFT, m->tmp) < 0){
				m->pc = curpc;
				return;
			}
			break;

		// TODO: any, last
		default:
			break;
		}
		m->ptmp = nil;
		break;
	case I_SWP:
		acc = m->acc;
		m->acc = m->bak;
		m->bak = acc;
		break;
	case I_SAV:
		m->bak = m->acc;
		break;
	case I_ADD:
		if(indir(m, op.a, &acc) < 0)
			break;

		m->acc += acc;
		break;
	case I_SUB:
		if(indir(m, op.a, &acc) < 0)
			break;

		m->acc -= acc;
		break;
	case I_NEG:
		m->acc = -m->acc;
		break;
	case I_JMP:
jmp:
		m->pc = op.a.imm;
		break;
	case I_JEZ:
		if(m->acc == 0)
			goto jmp;
		break;
	case I_JNZ:
		if(m->acc != 0)
			goto jmp;
		break;
	case I_JGZ:
		if(m->acc > 0)
			goto jmp;
		break;
	case I_JLZ:
		if(m->acc < 0)
			goto jmp;
		break;
	case I_JRO:
		if(indir(m, op.a, &acc) < 0)
			break;

		m->pc += acc;
		break;
	default:
		abort();
	}
}

void
tis_run(T21* m)
{
	for(;;)
		tis_step(m);
}
