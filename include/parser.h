#pragma once

#include <arpa/inet.h>
#include <cjson/cJSON.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stddef.h>
#include <sys/socket.h>
#include <sys/types.h>

typedef struct {
	char provider[64];
	char host[128];
	char country[64];
	int id;

	char ip[INET6_ADDRSTRLEN];

	double latency_ms;
	double download_speed_mbps;
	double upload_speed_mbps;

	int port;

} Server;

typedef struct {
	Server *items;
	size_t count;
} Servers;

typedef struct {
	Server **items;
	size_t count;
} ServerPointers;

Servers *import_servers_json(const char *servers_json_path);

void export_servers_json(Servers *servers, const char *servers_json_path);

void free_servers(Servers *servers);

char *parse_country(const char *json_buffer);

void populate_server_location_from_json(Server *srv, const cJSON *item);

bool update_servers_from_response(Server *servers, size_t start_idx, size_t count, const char *raw_json);