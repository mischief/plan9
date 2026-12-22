typedef struct Manager Manager;

#pragma incomplete Manager

int	manager_new(Manager **manager);
int manager_setup(Manager *manager, char *srvdir);
int manager_run(Manager *manager);
int manager_watch_pid(Manager *manager, Unit *u, int pid);
int manager_unwatch_pid(Manager *manager, Unit *u, int pid);
int manager_load_unit(Manager *manager, const char *path, Unit **ret);
