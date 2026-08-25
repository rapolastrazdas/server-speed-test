#include <http_client.h>

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

size_t write_callback(void *contents, size_t size, size_t nmemb, void *userp) {
	if (size > 0 && nmemb > SIZE_MAX / size) return 0;

	size_t total_size = size * nmemb;
	MemoryBuffer *mem = (MemoryBuffer *)userp;

	if (total_size > SIZE_MAX - mem->size - 1) return 0;

	char *ptr = realloc(mem->data, mem->size + total_size + 1);
	if (!ptr) return 0;

	mem->data = ptr;
	memcpy(&(mem->data[mem->size]), contents, total_size);
	mem->size += total_size;
	mem->data[mem->size] = '\0';

	return total_size;
}

size_t discard_callback(char *ptr, size_t size, size_t nmemb, void *userdata) {
	(void)ptr;
	(void)userdata;
	return size * nmemb;
}

CURLcode http_post_json(CURL *curl, const char *url, const char *payload, size_t payload_len,
                        MemoryBuffer *response_out) {
	struct curl_slist *headers = curl_slist_append(NULL, "Content-Type: application/json");
	if (!headers) return CURLE_OUT_OF_MEMORY;

	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
	curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload);
	curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)payload_len);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)response_out);
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);

	CURLcode res = curl_easy_perform(curl);

	curl_easy_setopt(curl, CURLOPT_POSTFIELDS, NULL);
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, NULL);
	curl_slist_free_all(headers);

	return res;
}