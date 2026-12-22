#include <u.h>
#include <libc.h>
#include <bench.h>
#include <mp.h>
#include <libsec.h>

DigestState *(*hashfn)(uchar *data, ulong dlen, uchar *digest, DigestState *state);
DigestState *(*hmacfn)(uchar *data, ulong dlen, uchar *key, ulong klen, uchar *digest, DigestState *state);

int i;
uchar block[8192];
uchar digest[SHA2_512dlen];

uchar key[40] = "I can eat glass and it doesn't hurt me.";

int keybytes;

uchar randombuf[1024];

void
benchaescbc(B *b)
{
	int i;
	AESstate s;

	setupAESstate(&s, key, keybytes, key);

	benchreset(b);

	for(i = 0; i < b->N; i++) {
		aesCBCencrypt(block, sizeof block, &s);
	}

	benchbytes(b, sizeof block);
}

void
benchbfcbc(B *b)
{
	int i;
	BFstate s;

	setupBFstate(&s, key, keybytes, nil);

	benchreset(b);

	for(i = 0; i < b->N; i++) {
		bfCBCencrypt(block, sizeof block, &s);
	}

	benchbytes(b, sizeof block);
}

void
benchrsagen2048(B *b)
{
	int i;
	RSApriv *p;

	for(i = 0; i < b->N; i++) {
		p = rsagen(2048, 65537, 0);
		assert(p);
		rsaprivfree(p);
	}
}

void
benchdsagen(B *b)
{
	int i;
	DSApriv *p;

	for(i = 0; i < b->N; i++) {
		p = dsagen(nil);
		assert(p);
		dsaprivfree(p);
	}
}

void
ecprivfree(ECpriv *priv)
{
	if(priv != nil) {
		mpfree(priv->x);
		mpfree(priv->y);
		mpfree(priv->d);
	}

	free(priv);
}

void
benchecgen(B *b)
{
	int i;
	ECdomain *dom;
	ECpriv *p;

	dom = mallocz(sizeof(*dom), 1);
	ecdominit(dom, secp256r1);
	assert(dom);

	benchreset(b);

	for(i = 0; i < b->N; i++) {
		p = ecgen(dom, nil);
		assert(p);
		ecprivfree(p);
	}

	ecdomfree(dom);
}

void
benchcurve25519(B *b)
{
	int i;

	for(i = 0; i < b->N; i++) {
		curve25519(randombuf, randombuf+32, randombuf+64);
	}
}

#define ONE_S 1000000000LL

static struct {
	char *name;
	void (*fn)(B*);
	int keybytes;
	vlong time;
} tests[] = {
	{"aes-cbc-128", benchaescbc, 16, ONE_S},
	{"aes-cbc-192", benchaescbc, 24, ONE_S},
	{"aes-cbc-256", benchaescbc, 32, ONE_S},
	{"blowfish-cbc-128", benchbfcbc, 16, ONE_S},
	{"blowfish-cbc-192", benchbfcbc, 24, ONE_S},
	{"blowfish-cbc-256", benchbfcbc, 32, ONE_S},
	{"rsagen-2048", benchrsagen2048, 0, ONE_S * 10},
	{"dsagen", benchdsagen, 0, ONE_S},
	{"ecgen", benchecgen, 0, ONE_S},
	{"curve25519", benchcurve25519, 0, ONE_S},
};

void
main(int argc, char *argv[])
{
	ARGBEGIN{
	}ARGEND

	genrandom(randombuf, sizeof randombuf);

	benchinit();

	for(i = 0; i < nelem(tests); i++){
		if(argv[0] != nil && strncmp(argv[0], tests[i].name, strlen(argv[0])) != 0)
			continue;
		keybytes = tests[i].keybytes;
		BENCHTIME = tests[i].time;
		bench(tests[i].name, tests[i].fn);
	}

	exits(nil);
}
