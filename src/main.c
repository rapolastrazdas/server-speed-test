#include "../include/locator.h"
#include "../include/parser.h"
#include "../include/speedtest.h"
#include <cjson/cJSON.h>
#include <cli.h>
#include <curl/curl.h>
#include <getopt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#define SERVERS_JSON_PATH "speedtest_server_list.json"
#define IP_API_BATCH_SIZE 100
#define TEST_TIMEOUT_S 15L

void print_help(void) {
	printf("Usage: speedtest [OPTIONS]\n");
	printf("Options:\n");
	printf(" -h, --help                    Show this help message and exit\n");
	printf(" -l, --location                Get user location (country)\n");
	printf(" -s, --server                  Find closest server by your IP address\n");
	printf(" -d, --download HOST [PORT]    Perform download speed test (default port: 8080)\n");
	printf(" -u, --upload   HOST [PORT]    Perform upload speed test (default port: 8080)\n");
	printf("Running without options performs an automated speed test.\n");
}

int main(int argc, char *argv[]) {
	Config config;

	if (parse_args(argc, argv, &config)) {
		print_help();
		return 1;
	}

	if (config.mode == MODE_HELP) {
		print_help();
		return 0;
	}

	curl_global_init(CURL_GLOBAL_ALL);

	if (config.mode == MODE_UPLOAD) {
		char target_url[512];
		if (config.hostname) {
			snprintf(target_url, sizeof(target_url), "http://%s:%d/speedtest/random4000x4000.jpg", config.hostname,
			         config.port);
			printf("Testing download from %s:%d...\n", config.hostname, config.port);
			double dl_speed = run_download_test(target_url, TEST_TIMEOUT_S);
			printf("Download Speed :\t%.3f Mbps\n", dl_speed);
		}
		curl_global_cleanup();
		return 0;
	}
	if (config.mode == MODE_DOWNLOAD) {
		char target_url[512];
		if (config.hostname) {
			snprintf(target_url, sizeof(target_url), "http://%s:%d/speedtest/upload.php", config.hostname, config.port);
			printf("Testing upload to %s:%d...\n", config.hostname, config.port);
			double ul_speed = run_upload_test(target_url, TEST_TIMEOUT_S);
			printf("Upload Speed   :\t%.3f Mbps\n", ul_speed);
		}
		curl_global_cleanup();
		return 0;
	}

	char *country = NULL;
	if (config.mode == MODE_AUTOTEST || config.mode == MODE_LOCATION || config.mode == MODE_SERVER) {
		printf("Obtaining device location via ip-api...\n");
		country = get_country_by_ip(NULL);
	}

	if (config.mode == MODE_LOCATION) {
		printf("Device Location :\t%s\n", country);
		curl_global_cleanup();
		free(country);
		return 0;
	}

	Servers *servers = import_servers_json(SERVERS_JSON_PATH);
	if (!servers) {
		fprintf(stderr, "[FATAL ERROR]: Could not initialize server data.\n");
		curl_global_cleanup();
		return 1;
	}

	ServerPointers filtered = {.items = NULL, .count = 0};

	filtered.items = process_servers_pipeline_parallel(servers->items, servers->count, &filtered.count);
	printf("DNS and latency resolutions successful for %zu addresses.\n", filtered.count);

	if (!filtered.items || filtered.count == 0) {
		fprintf(stderr, "[ERROR] Empty or NULL server list provided.\n");
		free_servers(servers);
		curl_global_cleanup();
		free(country);

		return 1;
	}

	Server *best_srv = find_best_latency_server(filtered);
	if (!best_srv) {
		fprintf(stderr, "[ERROR] Could not find a closest server.\n");
		free(filtered.items);
		free_servers(servers);
		curl_global_cleanup();
		free(country);
		return 1;
	}

	if (config.mode == MODE_SERVER) {
		printf("Device Location :\t%s\n", country);
		printf("Closest Server  :\t%s:%d (%s)\n", best_srv->host, best_srv->port, best_srv->country);

		free(filtered.items);
		free_servers(servers);
		curl_global_cleanup();
		free(country);
		return 0;
	}

	char target_url[512];
	snprintf(target_url, sizeof(target_url), "http://%s:%d/speedtest/upload.php", best_srv->host, best_srv->port);
	printf("Testing upload to %s:%d...\n", best_srv->host, best_srv->port);
	best_srv->upload_speed_mbps = run_upload_test(target_url, TEST_TIMEOUT_S);

	snprintf(target_url, sizeof(target_url), "http://%s:%d/speedtest/random2000x2000.jpg", best_srv->host,
	         best_srv->port);
	printf("Testing download from %s:%d...\n", best_srv->host, best_srv->port);
	best_srv->download_speed_mbps = run_download_test(target_url, TEST_TIMEOUT_S);

	printf("                  TEST RESULTS                    \n");
	printf("Device Location  :  %s\n", country);
	printf("Closest Server   :  %s:%d (%s)\n", best_srv->host, best_srv->port, best_srv->country);
	printf("Download Speed   :  %.3f Mbps\n", best_srv->download_speed_mbps);
	printf("Upload Speed     :  %.3f Mbps\n", best_srv->upload_speed_mbps);

	free(country);
	free(filtered.items);
	free_servers(servers);
	curl_global_cleanup();

	return 0;
}