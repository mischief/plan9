#include <u.h>
#include <libc.h>
#include <bio.h>

#include "tis.h"

void
main(int argc, char *argv[])
{
	int i;
	Port *in, *out;

	ARGBEGIN{
	}ARGEND

	tis_init();

	Biobuf *b = Bfdopen(0, OREAD);

	T21 m;

	memset(&m, 0, sizeof(m));
	m.trace = 1;

	if(tis_parse(&m, b) < 0)
		sysfatal("parse: %r");

	for(i = 0; i < m.nop; i++){
		fprint(2, "%d	%I\n", i, m.mem[i]);
	}

	int arr[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 999 };
	i = 0;

	in = &m.ports[P_LEFT][P_DIR_IN];
	out = &m.ports[P_RIGHT][P_DIR_OUT];

	int portv;
	portv = 0;

	out->v = &portv;

	while(portv != 45){
		if(in->v == nil && i < nelem(arr)){
			in->v = &arr[i++];
		}

		tis_step(&m);
	}
	fprint(2, "output: %d\n", portv);
}
