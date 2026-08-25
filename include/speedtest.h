#pragma once

#include <curl/curl.h>
#include <stdbool.h>

double run_download_test(const char *url, const long timeout_s);
double run_upload_test(const char *url, const long timeout_s);