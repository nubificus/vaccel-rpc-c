#include "twirp_client_util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>

#define SERVER_URL "http://localhost:8080"

static size_t write_callback(void *contents, size_t size, size_t nmemb, void *userp) {
	size_t real_size = size * nmemb;
	struct response_data *response = (struct response_data *)userp;

	response->data = realloc(response->data, response->size + real_size + 1);
	if (!response->data) {
		fprintf(stderr, "Not enough memory (realloc returned NULL)\n");
		return 0;
	}

	memcpy(&(response->data[response->size]), contents, real_size);
	response->size += real_size;
	response->data[response->size] = 0;

	return real_size;
}

int twirp_request(const char *service_method,
				struct prof_region *transport_plus_server_stats,
				const void *request_data,
				size_t request_size,
				struct response_data *response) {
	CURL *curl = curl_easy_init();
	if (!curl)
		return -1;

	char url[256];
	snprintf(url, sizeof(url), "%s/twirp/vaccel.service.Vaccel/%s", SERVER_URL, service_method);

	        fprintf(stderr, "%s:%d %s\n", __func__, __LINE__, service_method);
	struct curl_slist *headers = NULL;
	headers = curl_slist_append(headers, "Content-Type: application/protobuf");

	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_POSTFIELDS, request_data);
	curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, request_size);
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void *)response);

	prof_region_start(transport_plus_server_stats);

	CURLcode res = curl_easy_perform(curl);

	prof_region_stop(transport_plus_server_stats);

	curl_slist_free_all(headers);
	curl_easy_cleanup(curl);
	fprintf(stderr, "%s:%d res: %d\n", __func__, __LINE__, (res == CURLE_OK) ? 0 : -1);
	return (res == CURLE_OK) ? 0 : -1;
}
