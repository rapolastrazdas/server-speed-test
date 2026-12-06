#define _POSIX_C_SOURCE 200112L
#define _DEFAULT_SOURCE

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include <curl/curl.h>

#include "http_client.h"
#include "locator.h"
#include "parser.h"
#include "speedtest.h"

#define MAX_WORKERS 128
#define JITTER_CANDIDATE_COUNT 10
#define JITTER_SAMPLE_COUNT 10
#define JITTER_SAMPLE_TIMEOUT_MS 300

typedef struct {
	Server *servers;
	size_t start_idx;
	size_t end_idx;
	Server **resolved_ptrs;
	size_t *res_count;
	atomic_size_t *processed_count;
	pthread_mutex_t *lock;
} PipelineWorkerArgs;

#define IP(a, b, c, d) (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | ((uint32_t)(c) << 8) | (uint32_t)(d))

typedef struct {
	uint32_t network;
	int prefix_bits; // "/8" -> 8
} IpRange;

// ip in one of these -> not public
static const IpRange NOT_PUBLIC_RANGES[] = {
    {IP(127, 0, 0, 0), 8},    // loopback
    {IP(10, 0, 0, 0), 8},     // private
    {IP(172, 16, 0, 0), 12},  // private
    {IP(192, 168, 0, 0), 16}, // private
    {IP(169, 254, 0, 0), 16}, // link-local
    {IP(100, 64, 0, 0), 10},  // carrier-grade NAT
    {IP(0, 0, 0, 0), 8},      // "this network"
    {IP(224, 0, 0, 0), 4},    // multicast
    {IP(240, 0, 0, 0), 4},    // reserved
};

#define NOT_PUBLIC_RANGE_COUNT (sizeof(NOT_PUBLIC_RANGES) / sizeof(NOT_PUBLIC_RANGES[0]))

// compare only first prefix_bits bits
static bool is_in_range(uint32_t ip, IpRange range) {
	int shift = 32 - range.prefix_bits;
	return (ip >> shift) == (range.network >> shift);
}

static bool is_public_ip(const struct in_addr *addr) {
	if (!addr) { return false; }

	uint32_t ip = ntohl(addr->s_addr);

	for (size_t i = 0; i < NOT_PUBLIC_RANGE_COUNT; i++) {
		if (is_in_range(ip, NOT_PUBLIC_RANGES[i])) { return false; }
	}
	return true;
}

static double measure_http_latency_ms(const Server *srv, int timeout_ms) {
	if (!srv || srv->host[0] == '\0' || timeout_ms <= 0) return -1.0;

	CURL *curl = curl_easy_init();
	if (!curl) return -1.0;

	char url[512];
	int port = srv->port > 0 ? srv->port : 80;

	if (port == 443) {
		snprintf(url, sizeof(url), "https://%s/latency.txt", srv->host);
	} else {
		snprintf(url, sizeof(url), "http://%s:%d/latency.txt", srv->host, port);
	}

	char resolve_host[384];
	struct curl_slist *host_list = NULL;
	snprintf(resolve_host, sizeof(resolve_host), "%s:%d:%s", srv->host, port, srv->ip);
	host_list = curl_slist_append(NULL, resolve_host);

	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_RESOLVE, host_list);
	curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, discard_callback);
	curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, (long)timeout_ms);
	curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, (long)timeout_ms);
	curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
	curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);

	CURLcode res = curl_easy_perform(curl);
	double total_time_ms = -1.0;

	if (res == CURLE_OK) {
		double time_sec = 0.0;
		curl_easy_getinfo(curl, CURLINFO_TOTAL_TIME, &time_sec);
		total_time_ms = time_sec * 1000.0;
	}

	curl_slist_free_all(host_list);
	curl_easy_cleanup(curl);

	return total_time_ms;
}

static double measure_jitter_ms(const Server *srv, int samples, double *out_mean_latency) {
	if (!srv || samples < 2) return -1.0;
	if (samples > JITTER_SAMPLE_COUNT) samples = JITTER_SAMPLE_COUNT;

	double readings[JITTER_SAMPLE_COUNT];
	int count = 0;

	for (int i = 0; i < samples; i++) {
		double lat = measure_http_latency_ms(srv, JITTER_SAMPLE_TIMEOUT_MS);
		if (lat >= 0.0) readings[count++] = lat;
	}

	if (count < 2) return -1.0;

	double jitter_sum = 0.0;
	double latency_sum = readings[0];

	for (int i = 1; i < count; i++) {
		jitter_sum += fabs(readings[i] - readings[i - 1]);
		latency_sum += readings[i];
	}

	if (out_mean_latency) { *out_mean_latency = latency_sum / count; }

	return jitter_sum / (count - 1);
}

static int compare_server_latency(const void *a, const void *b) {
	const Server *srvA = *(const Server **)a;
	const Server *srvB = *(const Server **)b;

	if (!srvA && !srvB) return 0;
	if (!srvA) return 1;
	if (!srvB) return -1;

	if (srvA->latency_ms < 0.0 && srvB->latency_ms < 0.0) return 0;
	if (srvA->latency_ms < 0.0) return 1;
	if (srvB->latency_ms < 0.0) return -1;

	if (srvA->latency_ms < srvB->latency_ms) return -1;
	if (srvA->latency_ms > srvB->latency_ms) return 1;
	return 0;
}

static void *dns_and_latency_worker(void *arg) {
	PipelineWorkerArgs *w = (PipelineWorkerArgs *)arg;
	if (!w) return NULL;

	for (size_t i = w->start_idx; i < w->end_idx; i++) {
		Server *srv = &w->servers[i];
		srv->latency_ms = -1.0;

		if (srv->host[0] != '\0') {
			struct addrinfo hints;
			memset(&hints, 0, sizeof(hints));
			hints.ai_family = AF_INET;
			hints.ai_socktype = SOCK_STREAM;

			struct addrinfo *res = NULL;
			if (getaddrinfo(srv->host, NULL, &hints, &res) == 0 && res) {
				if (res->ai_addr && res->ai_family == AF_INET) {
					struct sockaddr_in *ipv4 = (struct sockaddr_in *)res->ai_addr;

					if (is_public_ip(&(ipv4->sin_addr))) {
						if (inet_ntop(AF_INET, &(ipv4->sin_addr), srv->ip, sizeof(srv->ip))) {
							srv->latency_ms = measure_http_latency_ms(srv, 1000);

							if (srv->latency_ms >= 0.0) {
								pthread_mutex_lock(w->lock);
								w->resolved_ptrs[(*w->res_count)++] = srv;
								pthread_mutex_unlock(w->lock);
							}
						}
					}
				}
				freeaddrinfo(res);
			}
		}
		atomic_fetch_add(w->processed_count, 1);
	}
	return NULL;
}

char *get_country_by_ip(const char *ip_address) {
	char url[256];

	if (ip_address && ip_address[0] != '\0') {
		snprintf(url, sizeof(url), "http://ip-api.com/json/%s?fields=status,country", ip_address);
	} else {
		snprintf(url, sizeof(url), "http://ip-api.com/json/?fields=status,country");
	}

	CURL *curl = curl_easy_init();
	if (!curl) return NULL;

	MemoryBuffer chunk;
	chunk.data = malloc(1);
	chunk.size = 0;

	if (!chunk.data) {
		curl_easy_cleanup(curl);
		return NULL;
	}
	chunk.data[0] = '\0';

	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)&chunk);
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 5L);

	char *result_country = NULL;
	CURLcode res = curl_easy_perform(curl);

	if (res == CURLE_OK && chunk.data) {
		result_country = parse_country(chunk.data);
	} else {
		fprintf(stderr, "[ERROR] Location request failed: %s\n", curl_easy_strerror(res));
	}

	curl_easy_cleanup(curl);
	free(chunk.data);

	return result_country;
}

Server **process_servers_pipeline_parallel(Server *servers, size_t srv_count, size_t *out_res_count) {
	if (out_res_count) *out_res_count = 0;
	if (!servers || srv_count == 0) return NULL;

	Server **resolved_ptrs = malloc(srv_count * sizeof(Server *));
	if (!resolved_ptrs) return NULL;

	size_t res_count = 0;
	atomic_size_t processed_count = 0;
	pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

	size_t num_threads = srv_count < MAX_WORKERS ? srv_count : MAX_WORKERS;
	if (num_threads == 0) {
		free(resolved_ptrs);
		return NULL;
	}

	pthread_t threads[MAX_WORKERS];
	PipelineWorkerArgs args[MAX_WORKERS];

	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setstacksize(&attr, 256 * 1024); // 256KB

	size_t items_per_thread = srv_count / num_threads;
	size_t spawned_threads = 0;

	for (size_t t = 0; t < num_threads; t++) {
		args[t].servers = servers;
		args[t].start_idx = t * items_per_thread;
		args[t].end_idx = (t == num_threads - 1) ? srv_count : (t + 1) * items_per_thread;
		args[t].resolved_ptrs = resolved_ptrs;
		args[t].res_count = &res_count;
		args[t].processed_count = &processed_count;
		args[t].lock = &lock;

		if (pthread_create(&threads[t], &attr, dns_and_latency_worker, &args[t]) != 0) {
			fprintf(stderr, "[ERROR] Failed to spawn worker thread %zu\n", t);
			break;
		}
		spawned_threads++;
	}
	pthread_attr_destroy(&attr);

	while (atomic_load(&processed_count) < srv_count) {
		printf("\rResolving each server's hostname into an IPv4 address, ensuring the IP is public, measuring its TCP "
		       "connection latency...  [%zu/%zu]",
		       atomic_load(&processed_count), srv_count);
		fflush(stdout);
		usleep(30000);
	}
	printf("\rResolving each server's hostname into an IPv4 address, ensuring the IP is public, measuring its TCP "
	       "connection latency...  [%zu/%zu]\n",
	       atomic_load(&processed_count), srv_count);

	for (size_t t = 0; t < spawned_threads; t++) { pthread_join(threads[t], NULL); }

	pthread_mutex_destroy(&lock);

	if (out_res_count) *out_res_count = res_count;
	if (res_count == 0) {
		free(resolved_ptrs);
		return NULL;
	}

	Server **shrunk = realloc(resolved_ptrs, res_count * sizeof(Server *));
	return shrunk ? shrunk : resolved_ptrs;
}

Server *find_best_latency_server(ServerPointers servers) {
	if (!servers.items || servers.count == 0) return NULL;

	Server **sorted = malloc(servers.count * sizeof(Server *));
	if (!sorted) return NULL;
	memcpy(sorted, servers.items, servers.count * sizeof(Server *));

	qsort(sorted, servers.count, sizeof(Server *), compare_server_latency);

	size_t candidate_count = servers.count < JITTER_CANDIDATE_COUNT ? servers.count : JITTER_CANDIDATE_COUNT;

	Server *best = NULL;
	double best_jitter = INFINITY;
	double best_latency = INFINITY;

	Server *fallback = (sorted[0] && sorted[0]->latency_ms >= 0.0) ? sorted[0] : NULL;

	printf("Measuring jitter on top %zu latency candidates...\n", candidate_count);
	printf("\nFound %zu candidates for testing:\n", candidate_count);
	for (size_t i = 0; i < candidate_count; i++) {
		Server *srv = sorted[i];
		if (!srv || srv->latency_ms < 0.0 || srv->ip[0] == '\0') continue;

		double mean_latency = srv->latency_ms;
		double jitter = measure_jitter_ms(srv, JITTER_SAMPLE_COUNT, &mean_latency);

		if (jitter < 0.0) {
			printf("  %s (%s): jitter sampling failed, skipping\n", srv->host, srv->ip);
			continue;
		}

		srv->latency_ms = mean_latency;

		if (best == NULL) {
			best = srv;
			best_jitter = jitter;
			best_latency = mean_latency;
			continue;
		}

		if (mean_latency < (best_latency - 10.0)) {
			best = srv;
			best_jitter = jitter;
			best_latency = mean_latency;
		} else if (fabs(mean_latency - best_latency) <= 10.0 && jitter < best_jitter) {
			best = srv;
			best_jitter = jitter;
			best_latency = mean_latency;
		}
	}
	printf("Chosing best server based on latency and jitter...\n");

	free(sorted);

	if (!best) {
		if (fallback) {
			printf("[WARN] Jitter sampling failed for all candidates, falling back to lowest raw latency.\n");
		}
		return fallback;
	}

	return best;
}