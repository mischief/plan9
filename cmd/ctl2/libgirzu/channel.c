#include <u.h>
#include <libc.h>
#include <thread.h>

void
eclose(Channel *c)
{
	if(chanclosing(c) >= 0)
		return;
	assert(sendul(c, 0) == 1);
	assert(chanclose(c) >= 0);
}

/* altnop(a, nelem(a)) */
void
altnop(Alt *a, int n)
{
	int i;

	for(i = 0; i < n - 1; i++)
		a[i].op = CHANNOP;
	a[i].op = CHANNOBLK;
}
