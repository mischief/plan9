#include <u.h>
#include <libc.h>
#include <auth.h>
#include <mp.h>
#include <libsec.h>

#include "rsa.h"
#include "factotum.h"

/* generate a key and return it in factotum format */
static char*
mktestkey(void)
{
	char *s;
	RSApriv *key;

	key = rsagen(2048, 6, 0);
	assert(key != nil);
	s = smprint("key proto=rsa role=sign hash=sha256 size=%d ek=%B !dk=%B n=%B !p=%B !q=%B !kp=%B !kq=%B !c2=%B",
		mpsignif(key->pub.n), key->pub.ek, key->dk,
		key->pub.n, key->p, key->q,
		key->kp, key->kq, key->c2);
	assert(s != nil);
	rsaprivfree(key);
	return s;
}

void
test_factotum_sign(void)
{
	int rv, slen;
	char *keystr;
	char data[] = "test message";
	uchar digest[SHA2_256dlen], *sgn;
	RSApriv *key;

	keystr = mktestkey();
	key = getrsakey(keystr, 1, nil);
	free(keystr);
	assert(key != nil);

	rv = factotum_write_ctl("key proto=rsa role=sign hash=sha256 size=%d ek=%B !dk=%B n=%B !p=%B !q=%B !kp=%B !kq=%B !c2=%B\n",
		mpsignif(key->pub.n), key->pub.ek, key->dk,
		key->pub.n, key->p, key->q,
		key->kp, key->kq, key->c2);

	assert(rv == 0);

	sha2_256((uchar*)data, strlen(data), digest, nil);

	sgn = factotum_sign(&key->pub, digest, SHA2_256dlen, &slen);
	assert(sgn != nil);

	rv = factotum_write_ctl("delkey proto=rsa n=%B\n", key->pub.n);
	assert(rv == 0);

	rsaprivfree(key);
}

void
main(int argc, char *argv[])
{
	fmtinstall('B', mpfmt);

	ARGBEGIN{
	}ARGEND

	test_factotum_sign();

	exits(nil);
}
