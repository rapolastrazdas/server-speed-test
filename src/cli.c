#include "cli.h"
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define DEFAULT_PORT 8080
#define MAX_PORT 65535

// option letter -> mode. -1 if letter unknown
static int mode_from_option(int opt) {
	switch (opt) {
	case 'h': return MODE_HELP;
	case 'l': return MODE_LOCATION;
	case 's': return MODE_SERVER;
	case 'd': return MODE_DOWNLOAD;
	case 'u': return MODE_UPLOAD;
	default: return -1;
	}
}

static bool is_speed_test_mode(int mode) {
	return mode == MODE_DOWNLOAD || mode == MODE_UPLOAD;
}

// text -> port. returns 1 if not a number or out of range
static int parse_port(const char *text, int *port) {
	char *end;
	long value = strtol(text, &end, 10);
	if (*end != '\0' || value <= 0 || value > MAX_PORT) { return 1; }

	*port = (int)value;
	return 0;
}

int parse_args(int argc, char *argv[], Config *config) {
	static struct option long_options[] = {
	    {"help", no_argument, 0, 'h'},           {"location", no_argument, 0, 'l'},     {"server", no_argument, 0, 's'},
	    {"download", required_argument, 0, 'd'}, {"upload", required_argument, 0, 'u'}, {0, 0, 0, 0}};

	int mode_count = 0;
	int opt;

	config->mode = MODE_AUTOTEST;
	config->hostname = NULL;
	config->port = DEFAULT_PORT;

	while ((opt = getopt_long(argc, argv, "hlsd:u:", long_options, NULL)) != -1) {
		int mode = mode_from_option(opt);
		if (mode < 0) { return 1; }

		config->mode = mode;
		if (is_speed_test_mode(mode)) { config->hostname = optarg; }

		mode_count++;
		if (mode_count > 1) {
			fprintf(stderr, "[ERROR] Cannot combine multiple mode flags.\n\n");
			return 1;
		}
	}

	// download / upload: optional port after host
	if (optind < argc && is_speed_test_mode(config->mode)) {
		if (parse_port(argv[optind], &config->port) != 0) {
			fprintf(stderr, "[ERROR] Invalid port number: %s\n\n", argv[optind]);
			return 1;
		}
		optind++;
	}

	if (optind < argc) {
		fprintf(stderr, "[ERROR] Unexpected argument: %s\n\n", argv[optind]);
		return 1;
	}

	return 0;
}
