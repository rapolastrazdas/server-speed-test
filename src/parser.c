#include "parser.h"
#include <cjson/cJSON.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void seperate_host_port(char *hostname, int *port) {
	if (!hostname || *hostname == '\0') return;

	if (port) *port = 8080;

	char *start = hostname;

	char *colon = strchr(start, ':');
	char *slash = strchr(start, '/');

	if (colon && (!slash || colon < slash)) {
		if (port) {
			int parsed_port = atoi(colon + 1);
			if (parsed_port > 0 && parsed_port <= 65535) { *port = parsed_port; }
		}
		*colon = '\0';
	} else if (slash) *slash = '\0';

	if (start != hostname) { memmove(hostname, start, strlen(start) + 1); }
}

static char *read_file(const char *path) {
	FILE *file = fopen(path, "rb");
	if (file == NULL) {
		perror("Error opening file");
		return NULL;
	}

	if (fseek(file, 0, SEEK_END) != 0) {
		fclose(file);
		return NULL;
	}

	long file_size = ftell(file);

	if (file_size < 0) {
		fclose(file);
		return NULL;
	}
	rewind(file);

	char *buffer = malloc(file_size + 1);
	if (buffer == NULL) {
		fclose(file);
		return NULL;
	}

	size_t bytes_read = fread(buffer, 1, file_size, file);
	if (bytes_read != (size_t)file_size && ferror(file)) {
		free(buffer);
		fclose(file);
		return NULL;
	}

	buffer[bytes_read] = '\0';

	fclose(file);
	return buffer;
}

static Servers *parse_servers(const char *json_buffer) {
	if (!json_buffer) return NULL;

	cJSON *root = cJSON_Parse(json_buffer);
	if (!root || !cJSON_IsArray(root)) {
		fprintf(stderr, "[ERROR] Invalid JSON array format.\n");
		if (root) cJSON_Delete(root);
		return NULL;
	}

	int array_size = cJSON_GetArraySize(root);
	if (array_size <= 0) {
		cJSON_Delete(root);
		return NULL;
	}

	Servers *servers = malloc(sizeof(Servers));
	if (!servers) {
		perror("[ERROR] Failed to allocate ServerList container");
		cJSON_Delete(root);
		return NULL;
	}

	servers->items = malloc(sizeof(Server) * array_size);
	if (!servers->items) {
		perror("[ERROR] Failed to allocate memory for server array");
		free(servers);
		cJSON_Delete(root);
		return NULL;
	}

	cJSON *item = NULL;
	size_t index = 0;

	cJSON_ArrayForEach(item, root) {
		cJSON *id = cJSON_GetObjectItemCaseSensitive(item, "id");
		cJSON *country = cJSON_GetObjectItemCaseSensitive(item, "country");
		cJSON *provider = cJSON_GetObjectItemCaseSensitive(item, "provider");
		cJSON *host = cJSON_GetObjectItemCaseSensitive(item, "host");
		cJSON *ip = cJSON_GetObjectItemCaseSensitive(item, "ip");
		cJSON *port = cJSON_GetObjectItemCaseSensitive(item, "port");

		Server *server = &servers->items[index];

		server->id = 0;
		server->provider[0] = '\0';
		server->host[0] = '\0';
		server->port = 0;
		server->ip[0] = '\0';
		server->download_speed_mbps = 0.0;
		server->upload_speed_mbps = 0.0;

		memset(server->country, 0, sizeof(server->country));

		if (cJSON_IsNumber(id)) { server->id = id->valueint; }
		if (cJSON_IsString(provider) && provider->valuestring) {
			snprintf(server->provider, sizeof(server->provider), "%s", provider->valuestring);
		}
		if (cJSON_IsString(host) && host->valuestring) {
			snprintf(server->host, sizeof(server->host), "%s", host->valuestring);
		}
		if (cJSON_IsNumber(port)) {
			server->port = port->valueint;
		} else if (server->host[0] != '\0') {
			seperate_host_port(server->host, &server->port);
		}
		if (cJSON_IsString(ip) && ip->valuestring) { snprintf(server->ip, sizeof(server->ip), "%s", ip->valuestring); }
		if (cJSON_IsString(country) && country->valuestring) {
			snprintf(server->country, sizeof(server->country), "%s", country->valuestring);
		}

		index++;
	}

	servers->count = index;
	cJSON_Delete(root);
	return servers;
}

Servers *import_servers_json(const char *servers_json_path) {
	char *raw_servers = read_file(servers_json_path);
	if (raw_servers == NULL) {
		fprintf(stderr, "Error: Failed to read speedtest_server_list.json\n");
		return NULL;
	}

	Servers *servers = parse_servers(raw_servers);
	free(raw_servers);

	if (servers == NULL) {
		fprintf(stderr, "Error: Failed to parse server list JSON\n");
		return NULL;
	}

	return servers;
}

void free_servers(Servers *servers) {
	if (!servers) return;

	if (servers->items) {
		free(servers->items);
		servers->items = NULL;
	}

	free(servers);
}

char *parse_country(const char *json_str) {
	if (!json_str) return NULL;

	cJSON *json = cJSON_Parse(json_str);
	if (!json) return NULL;

	cJSON *status = cJSON_GetObjectItemCaseSensitive(json, "status");
	if (!cJSON_IsString(status) || (status->valuestring && strcmp(status->valuestring, "success") != 0)) {
		cJSON_Delete(json);
		return NULL;
	}

	cJSON *country = cJSON_GetObjectItemCaseSensitive(json, "country");
	char *result = NULL;
	if (cJSON_IsString(country) && (country->valuestring != NULL)) { result = strdup(country->valuestring); }

	cJSON_Delete(json);
	return result;
}