#ifndef GATE_CURL_FAILURE_REASON_H
#define GATE_CURL_FAILURE_REASON_H
#include <curl/curl.h>
const char *gate_curl_failure_reason(CURLcode result, long status);
#endif
