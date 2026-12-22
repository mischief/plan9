#include <u.h>
#include <libc.h>
#include <mp.h>
#include <libsec.h>
#include <json.h>

#include <pool.h>

#include "json.h"
#include "rsa.h"
#include "acme.h"
#include "misc.h"
#include "factotum.h"

// to go live, use "https://acme-v01.api.letsencrypt.org/directory";
char *www = "/usr/web/.well-known/acme-challenge";
char *directory = "https://acme-staging.api.letsencrypt.org/directory";
char *agreement = "https://letsencrypt.org/documents/LE-SA-v1.1.1-August-1-2016.pdf";
char *accountkey = nil;
char *rsakey = nil;

Directory *dir;
RSApriv *key;

void init(void);

void
usage(void)
{
	fprint(2, "usage: %s [-j account.json] [-k account.key]\n", argv0);
	fprint(2, "	[-d directory] [-a agreement] domain [altnames...]\n");
	exits("usage");
}

void
print_rsa(RSApriv *privkey)
{
	char *tag="";
	print("key proto=rsa %s%ssize=%d ek=%B !dk=%B n=%B !p=%B !q=%B !kp=%B !kq=%B !c2=%B\n",
		tag ? tag : "", tag ? " " : "",
		mpsignif(privkey->pub.n), privkey->pub.ek,
		privkey->dk, privkey->pub.n, privkey->p, privkey->q,
		privkey->kp, privkey->kq, privkey->c2);
}

void
test_rsa_pkcs(void)
{
	RSApriv *privkey = nil;
	int bits = 1024;

	do{
		if(privkey)
			rsaprivfree(privkey);
		privkey = rsagen(bits, 0, 0);
	}while(mpsignif(privkey->pub.n) != bits);

	assert(privkey != nil);

	print_rsa(privkey);

	char *data = "test message";

	int slen;
	uchar *signd = signpkcs1v15(privkey, (uchar*)data, strlen(data), &slen);
	print("signed = %.*H\n", slen, signd);

	int rv;

	// now to try factotum.
	rv = factotum_write_ctl("key proto=rsa role=sign hash=sha256 size=%d ek=%B !dk=%B n=%B !p=%B !q=%B !kp=%B !kq=%B !c2=%B\n",
		mpsignif(privkey->pub.n), privkey->pub.ek,
		privkey->dk, privkey->pub.n, privkey->p, privkey->q,
		privkey->kp, privkey->kq, privkey->c2);

	assert(rv == 0);

	uchar digest[SHA2_256dlen];
	sha2_256((uchar*)data, strlen(data), digest, nil);

	int oslen;
	uchar *osignd = factotum_sign(&privkey->pub, digest, SHA2_256dlen, &oslen);
	print("err = %r\n");
	assert(osignd != nil);
	rv = factotum_write_ctl("delkey proto=rsa n=%B\n", privkey->pub.n);
	assert(rv == 0);
	print("signed = %.*H\n", oslen, osignd);
}

void
main(int argc, char *argv[])
{
	int i;

	JSONfmtinstall();
	fmtinstall('[', encodefmt);
	fmtinstall('H', encodefmt);
	fmtinstall('B', mpfmt);

	test_rsa_pkcs();
	exits(nil);

	ARGBEGIN{
	case 'j':
		accountkey = strdup(EARGF(usage()));
		break;
	case 'k':
		rsakey = strdup(EARGF(usage()));
		break;
	case 'd':
		directory = strdup(EARGF(usage()));
		break;
	case 'a':
		agreement = strdup(EARGF(usage()));
		break;
	default:
		usage();
	}ARGEND

	if(argc == 0)
		usage();

	char *domains = joinstr(argc, argv, ",");

	if(accountkey == nil){
		accountkey = smprint("/usr/%s/lib/acme/account.json", getuser());
		if(accountkey == nil)
			sysfatal("smprint: %r");
	}

	if(rsakey == nil){
		rsakey = smprint("/usr/%s/lib/acme/account.key", getuser());
		if(rsakey == nil)
			sysfatal("smprint: %r");
	}

	init();

	// do challenges for each domain.
	for(i = 0; i < argc; i++){
		print("creating authorization for %s...\n", argv[0]);
		char *authzresp = donewauthz(dir, key, argv[i]);
		if(authzresp == nil){
			fprint(2, "failed creating authorization: %r\n");
			exits("authz");
		}

		print("authzresp:\n%s\n", authzresp);

		ACMEChallenge *chaldat = json_parse_challenge(authzresp, nil);
		if(chaldat == nil)
			sysfatal("failed parsing challenge: %r");

		print("%s\n%s\n", chaldat->uri, chaldat->token);

		if(!dochallenge(dir, key, chaldat, www)){
			fprint(2, "failed to complete challenge: %r");
			exits("challenge");
		}
	}

	print("generating private key...\n");

	// make a csr..
	int bits = 4096;
	RSApriv *privkey = nil;

	do{
		if(privkey)
			rsaprivfree(privkey);
		privkey = rsagen(bits, 0, 0);
	}while(mpsignif(privkey->pub.n) != bits);

	char *tag="";
	print("key proto=rsa %s%ssize=%d ek=%B !dk=%B n=%B !p=%B !q=%B !kp=%B !kq=%B !c2=%B\n",
		tag ? tag : "", tag ? " " : "",
		mpsignif(privkey->pub.n), privkey->pub.ek,
		privkey->dk, privkey->pub.n, privkey->p, privkey->q,
		privkey->kp, privkey->kq, privkey->c2);

	char *subject = smprint("CN=%s", domains);
	free(domains);
	if(subject == nil)
		sysfatal("smprint: %r");

	poolcheck(mainmem);

	int certlen;
	uchar *csr = X509rsareq(privkey, subject, &certlen);

	char *csrpem = pem(csr, certlen, "CERTIFICATE REQUEST");

	print("CSR:\n%s\n", csrpem);

	char *certresp = donewcert(dir, key, csr, certlen);

	print("certresp:\n%s\n", certresp);

	exits(nil);
}

void
init(void)
{
	int l, n;
	char *pubbuf;

	pubbuf = snarf(rsakey, &n);
	if(pubbuf == nil || (key = parse_rsa(pubbuf) == nil){
		fprint(2, "can't access key: %r\n");
		fprint(2, "generate an rsa key before use:\n");
		fprint(2, "	mkdir -p $home/lib/acme\n");
		fprint(2, "	auth/rsagen -b 4096 -t 'role=sign hash=sha256' > $home/lib/acme/account.key\n");
		fprint(2, " cat $home/lib/acme/account.key > /mnt/factotum/ctl\n");
		exits("nokey");
	}

	// sanity check the key
	if(mptoi(key->ek) < 65537){
		fprint(2, "bad rsa key, exponent is %d, and the ACME server will reject it\n", mptoi(key->ek));
		exits("badkey");
	}

	// load server directory
	dir = parse_directory(directory);
	if(dir == nil){
		fprint(2, "failed to read server directory %s: %r", directory);
		exits("net");
	}

	if(access(accountkey, OREAD) < 0){
		// if the account key does not exist, assume we need to register.
		print("Registering with ACME server...\n");
		char *keytext = donewreg(dir, key, agreement);
		if(keytext == nil){
			// TODO: could check if Location header is set to grab old reg
			fprint(2, "failed to register with ACME server: %r");
			exits("net");
		}

		int kfd = create(accountkey, OWRITE, 0700);
		if(kfd < 0){
			fprint(2, "failed creating account JSON: %r");
			exits("create");
		}

		l = strlen(keytext);
		n = write(kfd, keytext, l);
		close(kfd);
		if(n != l){
			remove(accountkey);
			fprint(2, "failed to write account JSON: %r");
			exits("write");
		}

		print("Registration complete, account key stored at %s\n", accountkey);
	}
}
