#include <u.h>
#include <libc.h>
#include <thread.h>

#include "forward.h"
#include "manager.h"
#include "unit.h"

void
test_unit_name_to_type(void)
{
	int i;
	UnitType t;

	struct {
		const char *name;
		UnitType type;
	} tt[] = {
		{ "foo.service", UNIT_SERVICE },
		{ "/sys/lib/foo.service", UNIT_SERVICE },
		{ "bar", _UNIT_TYPE_INVALID },
	};

	for(i = 0; i < nelem(tt); i++){
		t = unit_name_to_type(tt[i].name);
		assert(t == tt[i].type);
	}
}

void
threadmain(int argc, char *argv[])
{
	ARGBEGIN{
	}ARGEND

	test_unit_name_to_type();

	exits(nil);
}
