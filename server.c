#include <microhttpd.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <vaccel.h>

#define PORT 8080

// Forward declarations of your RPC handlers
int CreateSession_Handler(const uint8_t *req_buf, size_t req_size, uint8_t **resp_buf, size_t *resp_size);
int UpdateSession_Handler(const uint8_t *req_buf, size_t req_size);
int DestroySession_Handler(const uint8_t *req_buf, size_t req_size);
int ImageClassification_Handler(const uint8_t *req_buf, size_t req_size, uint8_t **resp_buf, size_t *resp_size);
int RegisterResource_Handler(const uint8_t *req_buf, size_t req_size, uint8_t **resp_buf, size_t *resp_size);
int UnregisterResource_Handler(const uint8_t *req_buf, size_t req_size, uint8_t **resp_buf, size_t *resp_size);

struct ConnectionInfo {
    uint8_t *request_data;
    size_t request_size;
    size_t request_capacity;
};

// Called by libmicrohttpd repeatedly with POST data chunks
static int post_iterator(void *coninfo_cls, enum MHD_ValueKind kind, const char *key,
                         const char *filename, const char *content_type,
                         const char *transfer_encoding, const char *data, uint64_t off, size_t size) {
    struct ConnectionInfo *con_info = (struct ConnectionInfo *)coninfo_cls;

    size_t new_size = con_info->request_size + size;
    if (con_info->request_capacity < new_size) {
        size_t new_capacity = con_info->request_capacity == 0 ? 4096 : con_info->request_capacity;
        while (new_capacity < new_size)
            new_capacity *= 2;
        uint8_t *new_data = realloc(con_info->request_data, new_capacity);
        if (!new_data)
            return MHD_NO; // Fail if no memory
        con_info->request_data = new_data;
        con_info->request_capacity = new_capacity;
    }

    memcpy(con_info->request_data + con_info->request_size, data, size);
    con_info->request_size += size;
    fprintf(stderr, "post_iterator: received chunk size %zu, total %zu\n", size, con_info->request_size);

    return MHD_YES;
}

static struct vaccel_prof_region image_op_stats =
        VACCEL_PROF_REGION_INIT("vaccel_image_op");
// HTTP request handler
static int answer_to_connection(void *cls, struct MHD_Connection *connection,
                                const char *url, const char *method,
                                const char *version, const char *upload_data,
                                size_t *upload_data_size, void **con_cls) {
    struct ConnectionInfo *con_info = *con_cls;

    if (!con_info) { // New connection
        con_info = calloc(1, sizeof(struct ConnectionInfo));
        if (!con_info) return MHD_NO;
        *con_cls = con_info;
        return MHD_YES;
    }

    if (*upload_data_size != 0) {
        // Receive POST data chunk
        int ret = post_iterator(con_info, MHD_POSTDATA_KIND, NULL, NULL, NULL,
                             NULL, upload_data, 0, *upload_data_size);
    		//fprintf(stderr, "%s:%d upload data size: %d\n", __func__, __LINE__, *upload_data_size);
	*upload_data_size = 0;
	return ret;
    } else {
	
    	//fprintf(stderr, "%s:%d upload data size: %d\n", __func__, __LINE__, *upload_data_size);
	}

    // All data received when *upload_data_size == 0
    //fprintf(stderr, "answer_to_connection: total received %zu bytes\n", con_info->request_size);


    //fprintf(stderr, "%s:%d\n", __func__, __LINE__);
    // All data received; process request
    if (strcmp(method, "POST") != 0) {
        // Only POST supported for Twirp
	//fprintf(stderr, "%s:%d\n", __func__, __LINE__);
        const char *err_msg = "Only POST method allowed\n";
        struct MHD_Response *resp = MHD_create_response_from_buffer(strlen(err_msg),
                                                                    (void *)err_msg, MHD_RESPMEM_PERSISTENT);
        int ret = MHD_queue_response(connection, MHD_HTTP_METHOD_NOT_ALLOWED, resp);
        MHD_destroy_response(resp);
        free(con_info->request_data);
        free(con_info);
        *con_cls = NULL;
        return ret;
    }

    // Simplified dispatching: URL format: /twirp/vaccel.service.Vaccel/<Method>
    const char *method_name = strrchr(url, '/');
    if (!method_name || strlen(method_name) <= 1) {
        const char *err_msg = "Invalid RPC URL\n";
        struct MHD_Response *resp = MHD_create_response_from_buffer(strlen(err_msg),
                                                                    (void *)err_msg, MHD_RESPMEM_PERSISTENT);
	//fprintf(stderr, "%s:%d\n", __func__, __LINE__);
        int ret = MHD_queue_response(connection, MHD_HTTP_BAD_REQUEST, resp);
        MHD_destroy_response(resp);
        free(con_info->request_data);
        free(con_info);
        *con_cls = NULL;
        return ret;
    }
    method_name++; // skip '/'
	//fprintf(stderr, "%s:%d\n", __func__, __LINE__);
    //fprintf(stderr,"method: %s\n", method_name);

	//fprintf(stderr, "%s:%d\n", __func__, __LINE__);
    uint8_t *resp_buf = NULL;
    size_t resp_size = 0;
    int err = -1;

    if (strcmp(method_name, "CreateSession") == 0) {
        err = CreateSession_Handler(con_info->request_data, con_info->request_size, &resp_buf, &resp_size);
	//fprintf(stderr, "%s:%d\n", __func__, __LINE__);
    } else if (strcmp(method_name, "UpdateSession") == 0) {
        err = UpdateSession_Handler(con_info->request_data, con_info->request_size);
	//fprintf(stderr, "%s:%d\n", __func__, __LINE__);
    } else if (strcmp(method_name, "DestroySession") == 0) {
        err = DestroySession_Handler(con_info->request_data, con_info->request_size);
	//fprintf(stderr, "%s:%d\n", __func__, __LINE__);
    } else if (strcmp(method_name, "RegisterResource") == 0) {
        err = RegisterResource_Handler(con_info->request_data, con_info->request_size, &resp_buf, &resp_size);
	//fprintf(stderr, "%s:%d\n", __func__, __LINE__);
    } else if (strcmp(method_name, "UnregisterResource") == 0) {
        err = UnregisterResource_Handler(con_info->request_data, con_info->request_size, &resp_buf, &resp_size);
	//fprintf(stderr, "%s:%d\n", __func__, __LINE__);
    } else if (strcmp(method_name, "ImageClassification") == 0) {
	vaccel_prof_region_start(&image_op_stats);
        err = ImageClassification_Handler(con_info->request_data, con_info->request_size, &resp_buf, &resp_size);
	vaccel_prof_region_stop(&image_op_stats);
	//fprintf(stderr, "%s:%d\n", __func__, __LINE__);
    } else {
        const char *err_msg = "Unknown RPC method\n";
        struct MHD_Response *resp = MHD_create_response_from_buffer(strlen(err_msg),
                                                                    (void *)err_msg, MHD_RESPMEM_PERSISTENT);
	//fprintf(stderr, "%s:%d\n", __func__, __LINE__);
        int ret = MHD_queue_response(connection, MHD_HTTP_NOT_FOUND, resp);
        MHD_destroy_response(resp);
        free(con_info->request_data);
        free(con_info);
        *con_cls = NULL;
        return ret;
    }

    free(con_info->request_data);
    free(con_info);
    *con_cls = NULL;

    if (err != 0) {
        const char *err_msg = "Internal Server Error\n";
        struct MHD_Response *resp = MHD_create_response_from_buffer(strlen(err_msg),
                                                                    (void *)err_msg, MHD_RESPMEM_PERSISTENT);
        int ret = MHD_queue_response(connection, MHD_HTTP_INTERNAL_SERVER_ERROR, resp);
        MHD_destroy_response(resp);
        if (resp_buf) free(resp_buf);
        return ret;
    }

    // For UpdateSession or DestroySession, which have no response body, send empty 204
    if (!resp_buf || resp_size == 0) {
        struct MHD_Response *resp = MHD_create_response_from_buffer(0, NULL, MHD_RESPMEM_PERSISTENT);
        int ret = MHD_queue_response(connection, MHD_HTTP_NO_CONTENT, resp);
        MHD_destroy_response(resp);
        return ret;
    }

    // Send protobuf response
    struct MHD_Response *resp = MHD_create_response_from_buffer(resp_size, resp_buf, MHD_RESPMEM_MUST_FREE);
    MHD_add_response_header(resp, "Content-Type", "application/protobuf");
    int ret = MHD_queue_response(connection, MHD_HTTP_OK, resp);
    MHD_destroy_response(resp);
#if 0
    if (ret != MHD_YES) {
	fprintf(stderr, "is NO? : %d\n", MHD_NO == ret ? 1 : 0);
    
    }
    fprintf(stderr, "ret: %d\n", ret);
#endif
    return ret;
}

int main() {
    struct MHD_Daemon *daemon;

    daemon = MHD_start_daemon(MHD_USE_INTERNAL_POLLING_THREAD, PORT, NULL, NULL,
                             &answer_to_connection, NULL, MHD_OPTION_END);
    if (NULL == daemon) {
        fprintf(stderr, "Failed to start HTTP daemon\n");
        return 1;
    }

    printf("Twirp server running on http://localhost:%d\n", PORT);

    getchar(); // Wait for Enter key to quit (or implement signal handling)

    MHD_stop_daemon(daemon);
    vaccel_prof_region_print(&image_op_stats);
    return 0;
}
