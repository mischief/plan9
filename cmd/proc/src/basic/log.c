#include <u.h>
#include <libc.h>

#include "log.h"

static LogLevel log_max_level = LOG_INFO;

static const char* const log_level_table[_LOG_LEVEL_MAX] = {
	[LOG_EMERG] = "emerg",
	[LOG_ERROR] = "error",
	[LOG_INFO] = " info",
	[LOG_DEBUG] = "debug",
};

void
log_full(int level, char *fmt, ...)
{
	va_list v;
	char *newfmt;

	assert(level <= _LOG_LEVEL_MAX);

	if(level > log_max_level)
		return;

	newfmt = smprint("%s: %s\n", log_level_table[level], fmt);
	assert(newfmt);

	va_start(v, fmt);
	vfprint(2, newfmt, v);
	va_end(v);

	free(newfmt);
}

LogLevel
log_level_parse(char *level)
{
	int i;

	for(i = 0; i < nelem(log_level_table); i++){
		if(strcmp(level, log_level_table[i]) == 0)
			return (LogLevel)i;
	}

	werrstr("invalid log level %q", level);
	return _LOG_LEVEL_INVALID;
}

void
log_level_set(LogLevel l)
{
	assert(l >= LOG_EMERG && l < _LOG_LEVEL_MAX);
	log_max_level = l;
}
