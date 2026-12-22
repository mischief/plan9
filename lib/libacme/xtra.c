#include <u.h>
#include <libc.h>
#include <libsec.h>
#include <json.h>

#include "webfs.h"

char *directory = "https://acme-v01.api.letsencrypt.org/directory";

char*
base64url(uchar *data, int n)
{
	char *r;
	int l, i;

	r = smprint("%.*[", n, data);

	if(r == nil)
		return nil;

	l = strlen(r);

	print("%s\n", r);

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
jstring(JSON *j, char *key)
{
	JSON *jk;

	jk = jsonbyname(j, key);
	if(jk == nil)
		return nil;

	if(jk->t != JSONString)
		return nil;

	return strdup(jk->s);
}

char*
urlfromdir(char *dir, char *svc)
{
	Webfs *w;
	char *u;

	w = webfs(dir);
	if(w == nil)
		return nil;

	char *bod = webfsget(w);
	if(bod == nil){
		webfsfree(w);
		return nil;
	}

	JSON *j = jsonparse(bod);
	if(j == nil){
		webfsfree(w);
		return nil;
	}

	u = jstring(j, svc);
	if(u == nil){
		webfsfree(w);
		jsonfree(j);
		return nil;
	}

	return u;	
}

void
main(int argc, char *argv[])
{
	fmtinstall('[', encodefmt);

	ARGBEGIN{
	}ARGEND

	uchar buf[32];
	genrandom(buf, 32);
	char *r = base64url(buf, 32);
	assert(r != nil);
	print("%s\n", r);
	free(r);

	print("%s\n", urlfromdir(directory, "new-reg"));

	exits(nil);
}cpu% 
