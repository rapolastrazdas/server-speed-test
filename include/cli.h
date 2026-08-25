#pragma once

#include <stdbool.h>

typedef enum {
	MODE_AUTOTEST = 0,
	MODE_HELP,
	MODE_REFRESH,
	MODE_LOCATION,
	MODE_SERVER,
	MODE_DOWNLOAD,
	MODE_UPLOAD
} ExecutionMode;

typedef struct {
	char *hostname;
	int port;
	int mode;
} Config;

int parse_args(int argc, char *argv[], Config *config);