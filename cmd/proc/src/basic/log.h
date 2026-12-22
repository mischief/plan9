typedef enum {
	LOG_EMERG = 0,
	LOG_ERROR,
	LOG_INFO,
	LOG_DEBUG,
	_LOG_LEVEL_MAX,
	_LOG_LEVEL_INVALID = -1,
} LogLevel;

void log_full(LogLevel level, char *fmt, ...);
LogLevel log_level_parse(char *level);
void log_level_set(LogLevel l);

#define log_info(...) log_full(LOG_INFO, __VA_ARGS__)
#define log_error(...) log_full(LOG_ERROR, __VA_ARGS__)
#define log_debug(...) log_full(LOG_DEBUG, __VA_ARGS__)
