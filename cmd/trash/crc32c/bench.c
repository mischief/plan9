#include <u.h>
#include <libc.h>
#include <flate.h>
#include <bench.h>
#include "crc32c.h"

void
usage(void)
{
	fprint(2, "usage: %s\n", argv0);
	exits("usage");
}

uchar buf[1024];
ulong *tab;

void
crc32c_flate_1024(B *b)
{
	int i;
	ulong crc = ~0ULL;

	for(i = 0; i < b->N; i++){
		crc = blockcrc(tab, crc, buf, sizeof(buf));
	}

	USED(crc);
}

void
crc32c_sw_1024(B *b)
{
	int i;
	u64int crc = ~0ULL;

	for(i = 0; i < b->N; i++){
		crc = crc32c_sw(buf, sizeof(buf));
	}

	USED(crc);
}

void
crc32c_1024(B *b)
{
	int i;
	u64int crc = ~0ULL;

	for(i = 0; i < b->N; i++){
		crc = crc32c(buf, sizeof(buf));
	}

	USED(crc);
}

void
main(int argc, char *argv[])
{
	ARGBEGIN{
	default:
		usage();
	}ARGEND

	tab = mkcrctab(0x82F63B78);

	benchinit();

	memset(buf, 0x9, sizeof(buf));

	bench("crc32c_flate(1024)", crc32c_flate_1024);
	bench("crc32c_sw(1024)", crc32c_sw_1024);
	bench("crc32c(1024)", crc32c_1024);


	exits(nil);
}
