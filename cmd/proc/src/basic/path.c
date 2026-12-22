#include <u.h>
#include <libc.h>

char*
basename(char *path)
{
	char *pr;

	pr = utfrrune(path, '/');
	if(pr)
		pr++;
	else
		pr = path;

	return strdup(pr);
}
