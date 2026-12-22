#include <u.h>
#include <libc.h>
#include <mp.h>

char*
estrdup(char *s)
{
	char *r = strdup(s);
	if(r == nil)
		sysfatal("strdup %r");
	
	return r;
}

char*
base64url(uchar *data, int n)
{
	char *r;
	int l, i;

	r = smprint("%.*[", n, data);

	if(r == nil)
		sysfatal("smprint: %r");

	l = strlen(r);

	for(i = 0; i < l; i++){
		switch(r[i]){
		case '+':
			r[i] = '-';
			break;
		case '/':
			r[i] = '_';
			break;
		case '=':
			r[i] = '\0';
			break;
		}
	}

	return r;
}

char*
mpint2b64u(mpint *i)
{
	int len = (mpsignif(i)+7)/8;
	uchar *buf = mallocz(len, 1);
	if(buf == nil)
		sysfatal("mallocz: %r");

	mptober(i, buf, len);

	char *rbuf = base64url(buf, len);
	free(buf);

	setmalloctag(rbuf, getcallerpc(&i));

	return rbuf;
}

char*
joinstr(int argc, char **argv, char *c)
{
	int i;
	char *r;

	if(argc == 0)
		return nil;

	r = realloc(nil, strlen(argv[0])+1);
	if(r == nil)
		sysfatal("realloc: %r");

	strcpy(r, argv[0]);

	for(i = 1; i < argc; i++){
		r = realloc(r, strlen(r) + strlen(argv[i]) + 2);
		if(r == nil)
			sysfatal("realloc: %r");

		strcat(r, c);
		strcat(r, argv[i]);
	}

	return r;
}

char*
pem(uchar *data, int len, char *tag)
{
	char chunk[70];

	char *hdr = smprint("-----BEGIN %s-----\n", tag);
	char *tail = smprint("-----END %s-----\n", tag);

	if(hdr == nil || tail == nil)
		return nil;

	int elen = 2*len+3;
	char *enc = mallocz(elen, 1);
	if(enc == nil)
		return nil;

	elen = enc64(enc, elen, data, len);

	int olen = strlen(hdr) + strlen(tail) + elen + (elen/64) + 1;

	char *pembuf = mallocz(olen, 1);

	strcpy(pembuf, hdr);
	free(hdr);

	char *p = enc;

	while(elen > 0){
		chunk[0] = 0;
		snprint(chunk, sizeof(chunk), "%.64s\n", p);
		strcat(pembuf, chunk);
		p += 64;
		elen -= 64;
	}

	strcat(pembuf, tail);
	free(tail);

	free(enc);

	return pembuf;
}

// read a file, return pointer to buffer, with buffer length in olen.
// nil terminates content.
char*
snarf(char *path, int *olen)
{
	int fd, n;
	Dir *d;
	char *buf;

	fd = open(path, OREAD);
	if(fd < 0)
		return nil;

	d = dirfstat(fd);
	if(d == nil){
		close(fd);
		return nil;
	}

	buf = mallocz(d->length+1, 1);
	free(d);
	if(buf == nil){
		close(fd);
		return nil;
	}

	n = read(fd, buf, d->length);
	close(fd);
	if(n < 0){
		free(buf);
		return nil;
	}

	*olen = n;
	return buf;
}
