enum {
	I_NOP = 0,
	I_MOV,
	I_SWP,
	I_SAV,
	I_ADD,
	I_SUB,
	I_NEG,
	I_JMP,
	I_JEZ,
	I_JNZ,
	I_JGZ,
	I_JLZ,
	I_JRO,
	I_MAX,

	F_REG = 0x8000,

	R_ACC = 0,
	R_BAK,
	R_NIL,
	R_LEFT,
	R_RIGHT,
	R_UP,
	R_ANY,
	R_LAST,
	R_DOWN,

	P_LEFT = 0,
	P_RIGHT,
	P_UP,
	P_DOWN,
	P_MAX,

	P_DIR_IN = 0,
	P_DIR_OUT,
	P_DIR_MAX,
};

typedef struct Reg Reg;
struct Reg {
	int imm;
	uchar isreg;
};

typedef struct Op Op;
struct Op {
	char label[32];
	uchar ins;
	Reg a, b;
};

typedef struct Port Port;
struct Port {
	int *v;
};

typedef struct T21 T21;
struct T21 {
	Op mem[15];
	uint nop;

	uint pc;
	int acc;
	int bak;

	int tmp, *ptmp;
	Port ports[P_MAX][P_DIR_MAX];

	int trace;
};

void tis_init(void);
Op tis_op(uchar, Reg, Reg);

void tis_step(T21*);
int tis_parse(T21 *m, Biobuf *in);

#pragma varargck type "µ" Reg
#pragma varargck type "I" Op
