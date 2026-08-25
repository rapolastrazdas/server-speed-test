#define _POSIX_C_SOURCE 199309L

#include "speedtest.h"
#include "http_client.h"
#include "parser.h"

#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

double run_download_test(const char *url, const long timeout_s) {
	CURL *curl = curl_easy_init();
	if (!curl) return -1.0;

	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, discard_callback);
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "OoklaSpeedtest/1.0");
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, timeout_s);

	curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);

	double speed_mbps = -1.0;
	CURLcode res = curl_easy_perform(curl);

	// even if timeout still calculate speed, but stop transfer
	if (res == CURLE_OK || res == CURLE_OPERATION_TIMEDOUT) {
		long http_code = 0;
		curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

		if ((http_code >= 200 && http_code < 300)) {
			curl_off_t bytes_dl = 0;
			curl_off_t total_time_us = 0.0;

			curl_easy_getinfo(curl, CURLINFO_SIZE_DOWNLOAD_T, &bytes_dl);
			curl_easy_getinfo(curl, CURLINFO_TOTAL_TIME_T, &total_time_us);

			if (bytes_dl > 0 && total_time_us > 0.0) {
				double total_time_s = (double)total_time_us / 1000000.0;
				speed_mbps = ((double)bytes_dl * 8.0) / (total_time_s * 1000000.0);
			}
		} else {
			fprintf(stderr, "[HTTP ERROR] Server returned status code %ld\n", http_code);
		}
	} else {
		fprintf(stderr, "[CURL ERROR] Transfer failed: %s\n", curl_easy_strerror(res));
	}
	curl_easy_cleanup(curl);
	return speed_mbps;
}
double run_upload_test(const char *url, const long timeout_s) {
	CURL *curl = curl_easy_init();
	if (!curl) return -1.0;

	size_t payload_size = 10 * 1024 * 1024;
	char *payload = malloc(payload_size);
	if (!payload) {
		curl_easy_cleanup(curl);
		return -1.0;
	}
	memset(payload, 'X', payload_size);

	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_POST, 1L);
	curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload);
	curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)payload_size);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, discard_callback);
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "OoklaSpeedtest/1.0");
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, timeout_s);

	curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
	curl_easy_setopt(curl, CURLOPT_POSTREDIR, CURL_REDIR_POST_ALL);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);

	double speed_mbps = -1.0;
	CURLcode res = curl_easy_perform(curl);

	// even if timeout still calculate speed, but stop transfer
	if (res == CURLE_OK || res == CURLE_OPERATION_TIMEDOUT) {
		long http_code = 0;
		curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
		if (http_code >= 200 && http_code < 300) {
			curl_off_t bytes_sent = 0;
			curl_off_t total_time_us = 0.0;

			curl_easy_getinfo(curl, CURLINFO_SIZE_UPLOAD_T, &bytes_sent);
			curl_easy_getinfo(curl, CURLINFO_TOTAL_TIME_T, &total_time_us);

			if (bytes_sent > 0 && total_time_us > 0.0) {
				double total_time_s = (double)total_time_us / 1000000.0;
				speed_mbps = ((double)bytes_sent * 8.0) / (total_time_s * 1000000.0);
			}
		} else {
			fprintf(stderr, "[HTTP ERROR] Server returned status code %ld\n", http_code);
		}
	} else {
		fprintf(stderr, "[CURL ERROR] Transfer failed: %s\n", curl_easy_strerror(res));
	}
	free(payload);
	curl_easy_cleanup(curl);
	return speed_mbps;
}