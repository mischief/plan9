#include <u.h>
#include <libc.h>
#include <thread.h>

#include "exec.h"
#include "fragment.h"
#include "log.h"

#include "forward.h"
#include "manager.h"
#include "unit.h"
#include "service.h"

static void
service_init(Unit *u)
{
	assert(u);
	assert(u->type == UNIT_SERVICE);

	Service *s = (Service*)u;
	USED(s);
}

static void
service_done(Unit *u)
{
	assert(u);
	assert(u->type == UNIT_SERVICE);

	Service *s = (Service*)u;

	free(s->command);
	free(s->exitstatus);
}

static int
service_load(Unit *u)
{
	int r;
	char *v;
	Fragment *frag;

	assert(u);
	assert(u->type == UNIT_SERVICE);

	Service *s = (Service*)u;

	r = fragment_open(u->fragment_path, &frag);
	if(r < 0)
		return r;

	s->mtime = fragment_mtime(frag);

	v = fragment_get_key(frag, "service", "restart");
	if(v != nil){
		s->restart = service_restart_from_string(v);
		if(s->restart == _SERVICE_RESTART_INVALID){
			log_error("%s: invalid restart policy '%s'", s->id, v);
			free(v);
			r = -1;
			goto out;
		}

		free(v);
	}

	s->command = fragment_get_key(frag, "service", "execstart");

out:
	fragment_close(frag);

	return r;
}

static int
service_start(Unit *u)
{
	assert(u);
	assert(u->type == UNIT_SERVICE);

	Service *s = (Service*)u;

	log_debug("starting %q", s->id);

	s->pid = spawn("%s", s->command);
	if(s->pid < 0){
		log_debug("failed starting %q: %r", s->id);
		s->state = SERVICE_FAILED;
		return -1;
	}

	s->state = SERVICE_RUNNING;

	unit_watch_pid(u, s->pid);
	return 0;
}

static int
service_stop(Unit *u)
{
	int r;

	assert(u);
	assert(u->type == UNIT_SERVICE);

	Service *s = (Service*)u;

	log_debug("stopping %q", s->id);

	r = postnote(PNGROUP, s->pid, "interrupt");
	/* unstoppable */
	if(r == -1){
		log_error("failed to stop %q (pid %d): %r", s->id, s->pid);
		return 0;
	}

	return 0;
}

static int
service_should_restart(Service *s, ServiceResult res)
{
	assert(s);

	switch(s->restart){
	case SERVICE_RESTART_NO:
		return 0;
	case SERVICE_RESTART_ON_SUCCESS:
		return res == SERVICE_RESULT_SUCCESS;
	case SERVICE_RESTART_ON_FAILURE:
		return res != SERVICE_RESULT_SUCCESS;
	case SERVICE_RESTART_ALWAYS:
		return 1;
	default:
		log_info("unhandled service restart/result %s/%s",
			service_restart_to_string(s->restart),
			service_result_to_string(res));
		abort();
	}

	/* not reached */
	return 0;
}

static void
service_waitmsg(Unit *u, Waitmsg *w)
{
	Service *s;
	ServiceResult f;

	assert(u);
	assert(w);

	s = (Service*)u;

	if(w->msg[0] == '\0')
		f = SERVICE_RESULT_SUCCESS;
	else if(strstr(w->msg, "sys:") != nil)
		f = SERVICE_RESULT_SYS;
	else if(strstr(w->msg, "interrupt") != nil)
		f = SERVICE_RESULT_INTERRUPT;
	else if(strstr(w->msg, "alarm") != nil)
		f = SERVICE_RESULT_ALARM;
	else if(strstr(w->msg, "hangup") != nil)
		f = SERVICE_RESULT_HANGUP;
	else
		f = SERVICE_RESULT_FAILURE;

	log_debug("%s: child %d exited, result: %s: %q", s->id, w->pid, service_result_to_string(f), w->msg);

	assert(unit_unwatch_pid(u, w->pid) == 0);

	if(service_should_restart(s, f)){
		/* oops */
		assert(service_start(s) >= 0);
	}
}

static int
service_serialize(Unit *u, int fd)
{
	int r;

	assert(u);
	assert(u->type == UNIT_SERVICE);
	assert(fd >= 0);

	Service *s = (Service*)u;

	r = unit_serialize_item(u, fd, "command", s->command);
	if(r < 0)
		return r;
	r = unit_serialize_item(u, fd, "exit-status", s->exitstatus);
	if(r < 0)
		return r;

	return 0;
}

static const char* const service_restart_table[_SERVICE_RESTART_MAX] = {
        [SERVICE_RESTART_NO] = "no",
        [SERVICE_RESTART_ON_SUCCESS] = "on-success",
        [SERVICE_RESTART_ON_FAILURE] = "on-failure",
        [SERVICE_RESTART_ON_ABNORMAL] = "on-abnormal",
        [SERVICE_RESTART_ON_WATCHDOG] = "on-watchdog",
        [SERVICE_RESTART_ON_ABORT] = "on-abort",
        [SERVICE_RESTART_ALWAYS] = "always",
};

ServiceRestart
service_restart_from_string(const char *restart)
{
	int i;
	ServiceRestart r;

	r = _SERVICE_RESTART_INVALID;

	for(i = 0; i < _SERVICE_RESTART_MAX; i++){
		if(strcmp(restart, service_restart_table[i]) == 0){
			r = i;
			break;
		}
	}

	return r;
}

const char *
service_restart_to_string(ServiceRestart i)
{
	if(i < 0 || i >= _SERVICE_RESTART_MAX)
		return nil;

	return service_restart_table[i];
}

static const char* const service_result_table[_SERVICE_RESULT_MAX] = {
	[SERVICE_RESULT_SUCCESS] = "success",
	[SERVICE_RESULT_SYS] = "sys",
	[SERVICE_RESULT_INTERRUPT] = "interrupt",
	[SERVICE_RESULT_ALARM] = "alarm",
	[SERVICE_RESULT_HANGUP] = "hangup",
	[SERVICE_RESULT_FAILURE] = "failure",
};

const char*
service_result_to_string(ServiceResult i)
{
	if(i < 0 || i >= _SERVICE_RESULT_MAX)
		return nil;

	return service_result_table[i];
}

const UnitVTable service_vtable = {
	.object_size = sizeof(Service),
	.init = service_init,
	.done = service_done,
	.load = service_load,
	.start = service_start,
	.stop = service_stop,
	.waitmsg = service_waitmsg,
	.serialize = service_serialize,
};
