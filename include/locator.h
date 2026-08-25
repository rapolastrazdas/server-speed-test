#pragma once

#include "parser.h"

char *get_country_by_ip(const char *ip_address);

int get_public_ip(char *out_ip_buffer, size_t max_size);

Server **process_servers_pipeline_parallel(Server *servers, size_t srv_count, size_t *out_res_count);

Server *find_best_latency_server(ServerPointers servers);