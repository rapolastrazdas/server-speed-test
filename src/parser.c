#include "parser.h"
#include <cjson/cJSON.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_PORT 8080
#define MAX_PORT 65535

// text -> port. bad or out of range -> DEFAULT_PORT
static int port_from_text(const char *text) {
	long value = strtol(text, NULL, 10);
	if (value > 0 && value <= MAX_PORT) { return (int)value; }
	return DEFAULT_PORT;
}

// "host:port/path" -> hostname = "host", port = number
static void separate_host_port(char *hostname, int *port) {
	if (!hostname || *hostname == '\0') { return; }

	int unused_port;
	if (!port) { port = &unused_port; } // caller may not want port

	// host ends at first ":" or "/"
	size_t host_end = strcspn(hostname, ":/");

	if (hostname[host_end] == ':') {
		*port = port_from_text(hostname + host_end + 1);
	} else {
		*port = DEFAULT_PORT;
	}
	hostname[host_end] = '\0';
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

// memory for "count" servers. NULL if count 0 or no memory
static Servers *create_servers(int count) {
	if (count <= 0) return NULL;

	Servers *servers = malloc(sizeof(Servers));
	if (!servers) {
		perror("[ERROR] Failed to allocate ServerList container");
		return NULL;
	}

	servers->items = malloc(sizeof(Server) * count);
	if (!servers->items) {
		perror("[ERROR] Failed to allocate memory for server array");
		free(servers);
		return NULL;
	}

	servers->count = 0;
	return servers;
}

static void init_server(Server *server) {
	memset(server, 0, sizeof(*server));
}

// copy only if json value is text
static void copy_string(char *dest, size_t size, const cJSON *value) {
	if (cJSON_IsString(value) && value->valuestring) { snprintf(dest, size, "%s", value->valuestring); }
}

static void fill_server_from_json(Server *server, const cJSON *item) {
	const cJSON *id = cJSON_GetObjectItemCaseSensitive(item, "id");
	const cJSON *port = cJSON_GetObjectItemCaseSensitive(item, "port");

	init_server(server);

	if (cJSON_IsNumber(id)) { server->id = id->valueint; }

	copy_string(server->provider, sizeof(server->provider), cJSON_GetObjectItemCaseSensitive(item, "provider"));
	copy_string(server->host, sizeof(server->host), cJSON_GetObjectItemCaseSensitive(item, "host"));
	copy_string(server->ip, sizeof(server->ip), cJSON_GetObjectItemCaseSensitive(item, "ip"));
	copy_string(server->country, sizeof(server->country), cJSON_GetObjectItemCaseSensitive(item, "country"));

	// no "port" field -> take port from host ("host:port")
	if (cJSON_IsNumber(port)) {
		server->port = port->valueint;
	} else if (server->host[0] != '\0') {
		separate_host_port(server->host, &server->port);
	}
}

static Servers *parse_servers(const char *json_buffer) {
	if (!json_buffer) return NULL;

	cJSON *root = cJSON_Parse(json_buffer);
	if (!cJSON_IsArray(root)) {
		fprintf(stderr, "[ERROR] Invalid JSON array format.\n");
		cJSON_Delete(root);
		return NULL;
	}

	Servers *servers = create_servers(cJSON_GetArraySize(root));
	if (servers) {
		cJSON *item = NULL;
		cJSON_ArrayForEach(item, root) {
			fill_server_from_json(&servers->items[servers->count], item);
			servers->count++;
		}
	}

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