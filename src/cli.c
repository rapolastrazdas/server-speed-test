#include "cli.h"
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int parse_args(int argc, char *argv[], Config *config) {
	static struct option long_options[] = {
	    {"help", no_argument, 0, 'h'},           {"location", no_argument, 0, 'l'},     {"server", no_argument, 0, 's'},
	    {"download", required_argument, 0, 'd'}, {"upload", required_argument, 0, 'u'}, {0, 0, 0, 0}};

	int mode_set_count = 0;
	int opt;

	config->mode = MODE_AUTOTEST;
	config->hostname = NULL;
	config->port = 8080;

	while ((opt = getopt_long(argc, argv, "hlsd:u:", long_options, NULL)) != -1) {
		switch (opt) {
		case 'h':
			config->mode = MODE_HELP;
			mode_set_count++;
			break;
		case 'l':
			config->mode = MODE_LOCATION;
			mode_set_count++;
			break;
		case 's':
			config->mode = MODE_SERVER;
			mode_set_count++;
			break;
		case 'd':
			config->mode = MODE_DOWNLOAD;
			config->hostname = optarg;
			mode_set_count++;
			break;
		case 'u':
			config->mode = MODE_UPLOAD;
			config->hostname = optarg;
			mode_set_count++;
			break;
		default: return 1;
		}

		if (mode_set_count > 1) {
			fprintf(stderr, "[ERROR] Cannot combine multiple mode flags.\n\n");
			return 1;
		}
	}
	if (optind < argc) {
		if (config->mode == MODE_DOWNLOAD || config->mode == MODE_UPLOAD) {
			char *endptr;
			long p = strtol(argv[optind], &endptr, 10);
			if (*endptr == '\0' && p > 0 && p <= 65535) {
				config->port = (int)p;
				optind++;
			} else {
				fprintf(stderr, "[ERROR] Invalid port number: %s\n\n", argv[optind]);
				return 1;
			}
		}
	}

	if (optind < argc) {
		fprintf(stderr, "[ERROR] Unexpected argument: %s\n\n", argv[optind]);
		return 1;
	}

	return 0;
}
