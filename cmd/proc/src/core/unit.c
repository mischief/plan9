#include <u.h>
#include <libc.h>
#include <thread.h>

#include "forward.h"
#include "manager.h"
#include "unit.h"
#include "service.h"

const UnitVTable* const unit_vtable[_UNIT_TYPE_MAX] = {
	[UNIT_SERVICE] = &service_vtable,
};

static const char* const unit_type_table[_UNIT_TYPE_MAX] = {
	[UNIT_SERVICE] = "service",
};

int
unit_init(Unit *u, Manager *m)
{
	assert(u);
	assert(m);

	u->manager = m;

	return 0;
}

int
unit_serialize(Unit *u, int fd)
{
	int r;

	assert(u);
	assert(fd >= 0);

	r = UNIT_VTABLE(u)->serialize(u, fd);
	return r;
}

int
unit_serialize_item(Unit *u, int fd, const char *key, const char *value)
{
	assert(u);
	assert(fd >= 0);
	assert(key);

	if(value == nil)
		return 0;

	return fprint(fd, "%s=%s", key, value);
}

UnitType
unit_name_to_type(const char *name)
{
	int i, n;
	UnitType t;
	const char *tname, *p;

	assert(name);

	n = strlen(name);
	t = _UNIT_TYPE_INVALID;
	p = utfrune(name, '.');

	if(p == nil)
		return t;

	p++;

	for(i = 0; i < _UNIT_TYPE_MAX; i++){
		tname = unit_type_table[i];
		if(n < strlen(tname))
			continue;

		if(strcmp(p, tname) == 0)
			return i;
	}

	return t;
}

void
unit_incref(void *v)
{
	Unit *u;

	u = v;
	assert(u);
	incref(u);
}

void
unit_decref(void *v)
{
	Unit *u;

	u = v;
	assert(u);
	if(decref(u) == 0){
		// free unit here...
	}
}

int
unit_watch_pid(Unit *u, int pid)
{
	assert(u);
	assert(pid >= 1);

	return manager_watch_pid(u->manager, u, pid);
}

int
unit_unwatch_pid(Unit *u, int pid)
{
	assert(u);
	assert(pid >= 1);

	return manager_unwatch_pid(u->manager, u, pid);
}
