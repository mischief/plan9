#include <u.h>
#include <libc.h>
#include "crc32c.h"

static int bad;

static u32int
bitwise(uchar *p, long n)
{
	int i;
	u32int c;

	c = ~0;
	while(n--){
		c ^= *p++;
		for(i = 0; i < 8; i++)
			c = (c>>1) ^ ((c&1) ? 0x82F63B78 : 0);
	}
	return ~c;
}

static void
check(char *name, uchar *p, long n, u32int want)
{
	u32int hw, sw;

	hw = crc32c(p, n);
	sw = crc32c_sw(p, n);
	if(hw != want || sw != want){
		fprint(2, "%s: len %ld: want %.8ux asm %.8ux sw %.8ux\n", name, n, want, hw, sw);
		bad++;
	}
}

void
main(void)
{
	static uchar b[5000];
	int i, off, n;

	/* standard vectors, the 32 byte ones are from rfc3720 */
	check("empty", b, 0, 0);
	check("digits", (uchar*)"123456789", 9, 0xE3069283);
	check("zeros", b, 32, 0x8A9136AA);
	memset(b, 0xff, 32);
	check("ones", b, 32, 0x62A8AB43);
	for(i = 0; i < 32; i++)
		b[i] = i;
	check("ascending", b, 32, 0x46DD794E);
	for(i = 0; i < 32; i++)
		b[i] = 31-i;
	check("descending", b, 32, 0x113FDB5C);

	srand(1);
	for(i = 0; i < sizeof(b); i++)
		b[i] = nrand(256);
	for(off = 0; off < 16; off++)
		for(n = 0; n <= 4100; n += n < 300 ? 1 : 97)
			check("random", b+off, n, bitwise(b+off, n));

	if(bad)
		sysfatal("%d failures", bad);
	print("ok\n");
	exits(nil);
}
