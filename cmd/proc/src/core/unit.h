typedef enum {
	UNIT_SERVICE = 0,
	_UNIT_TYPE_MAX,
	_UNIT_TYPE_INVALID = -1,
} UnitType;

typedef enum {
	SERVICE_DEAD = 0,
	SERVICE_RUNNING,
	SERVICE_FAILED,
	_SERVICE_STATE_MAX,
	_SERVICE_STATE_INVALID = -1,
} ServiceState;

typedef struct Unit Unit;

struct Unit {
	Ref;
	Manager *manager;
	UnitType type;
	char *id;
	char *fragment_path;
	ulong mtime;
	int pid;

	int transient;
};

typedef struct UnitVTable UnitVTable;

struct UnitVTable {
	uintptr object_size;
	void (*init)(Unit *u);
	void (*done)(Unit *u);
	int (*load)(Unit *u);
	int (*start)(Unit *u);
	int (*stop)(Unit *u);
	void (*waitmsg)(Unit *u, Waitmsg *w);
	int (*serialize)(Unit *u, int fd);
};

extern const UnitVTable * const unit_vtable[_UNIT_TYPE_MAX];

#define UNIT_VTABLE(u) unit_vtable[(u)->type]

int unit_init(Unit *u, Manager *m);
int unit_serialize(Unit *u, int fd);
int unit_serialize_item(Unit *u, int fd, const char *key, const char *value);
UnitType unit_name_to_type(const char *name);
void unit_incref(void *v);
void unit_decref(void *v);
int unit_watch_pid(Unit *u, int pid);
int unit_unwatch_pid(Unit *u, int pid);
