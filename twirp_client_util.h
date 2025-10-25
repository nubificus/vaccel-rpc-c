#ifndef TWIRP_CLIENT_UTIL_H
#define TWIRP_CLIENT_UTIL_H

#include <stddef.h>
#include "prof.h"

struct response_data {
	char *data;
	size_t size;
};

int twirp_request(const char *service_method,
				struct prof_region *transport_plus_server_stats,
				const void *request_data,
				size_t request_size,
				struct response_data *response);

#endif // TWIRP_CLIENT_UTIL_H
