typedef enum {
	SERVICE_RESTART_NO = 0,
	SERVICE_RESTART_ON_SUCCESS,
	SERVICE_RESTART_ON_FAILURE,
	SERVICE_RESTART_ON_ABNORMAL,
	SERVICE_RESTART_ON_WATCHDOG,
	SERVICE_RESTART_ON_ABORT,
	SERVICE_RESTART_ALWAYS,
	_SERVICE_RESTART_MAX,
	_SERVICE_RESTART_INVALID = -1,
} ServiceRestart;

typedef enum {
	SERVICE_RESULT_SUCCESS,
	SERVICE_RESULT_SYS,
	SERVICE_RESULT_INTERRUPT,
	SERVICE_RESULT_ALARM,
	SERVICE_RESULT_HANGUP,
	SERVICE_RESULT_FAILURE,
	_SERVICE_RESULT_MAX,
	_SERVICE_RESULT_INVALID = 1,
} ServiceResult;

typedef struct Service Service;

struct Service {
	Unit;

	ServiceState state;
	ServiceRestart restart;

	/* command + arguments */
	char *command;

	int stdin_fd;
	int stdout_fd;
	int stderr_fd;

	/* if the command has exited, the status */
	char *exitstatus;
};

extern const UnitVTable service_vtable;

int service_new(char *command, Service **service);

ServiceRestart service_restart_from_string(const char *restart);
const char *service_restart_to_string(ServiceRestart i);
const char* service_result_to_string(ServiceResult i);
