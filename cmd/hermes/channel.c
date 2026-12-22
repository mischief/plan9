#include <u.h>
#include <libc.h>
#include <thread.h>

#include "hash.h"
#include "client.h"
#include "channel.h"

IrcChannel*
mkircchannel(char *name)
{
	IrcChannel *ch;

	ch = mallocz(sizeof(*ch), 1);

	strncpy(ch->name, name, sizeof(ch->name)-1);
	ch->users = newhash();

	return ch;
}
