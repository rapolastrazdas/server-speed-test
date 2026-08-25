#pragma once

#include <curl/curl.h>
#include <stddef.h>

typedef struct {
	char *data;
	size_t size;
} MemoryBuffer;

size_t write_callback(void *contents, size_t size, size_t nmemb, void *userp);

size_t discard_callback(char *ptr, size_t size, size_t nmemb, void *userdata);

CURLcode http_post_json(CURL *curl, const char *url, const char *payload, size_t payload_len,
                        MemoryBuffer *response_out);