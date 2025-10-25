#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "resource.pb-c.h"
#include "session.pb-c.h"  // Generated protobuf-c header for session messages
#include "empty.pb-c.h"  // Generated protobuf-c header for session messages
#include "genop.pb-c.h"  // Generated protobuf-c header for session messages
#include "vaccel.h"


typedef struct SessionNode {
    int64_t id;
    struct vaccel_session session;
    struct SessionNode *next;
} SessionNode;


typedef struct ResourceNode {
    int64_t id;
    struct vaccel_resource res;
    struct ResourceNode* next;
} ResourceNode;

static SessionNode *sessions_head = NULL;
static pthread_mutex_t sessions_mutex = PTHREAD_MUTEX_INITIALIZER;
static ResourceNode *resources_head = NULL;
static pthread_mutex_t resources_mutex = PTHREAD_MUTEX_INITIALIZER;


// Helper to find session by ID (caller must handle locking)
static SessionNode *find_session_node_locked(int64_t id) {
    SessionNode *cur = sessions_head;
    while (cur) {
        if (cur->id == id) return cur;
        cur = cur->next;
    }
    return NULL;
}

// Find resource node by id, caller must hold resources_mutex
static ResourceNode *find_resource_locked(int64_t resource_id) {
    ResourceNode *cur = resources_head;
    while (cur) {
        if (cur->id == resource_id)
            return cur;
        cur = cur->next;
    }
    return NULL;
}

int RegisterResource_Handler(const uint8_t *req_buf, size_t req_size,
                             uint8_t **resp_buf, size_t *resp_size) {
    Vaccel__Resource__RegisterRequest *req =
        vaccel__resource__register_request__unpack(NULL, req_size, req_buf);
    if (!req)
        return -1; // Failed to unpack request

    // Find the session
    pthread_mutex_lock(&sessions_mutex);
    SessionNode *sess_node = find_session_node_locked(req->session_id);
    pthread_mutex_unlock(&sessions_mutex);
    if (!sess_node) {
        vaccel__resource__register_request__free_unpacked(req, NULL);
        return -2; // Invalid session
    }

    struct vaccel_resource *res = NULL;
    int err = 0;

    if (req->resource_id <= 0) {
        // New resource
	ResourceNode *node = malloc(sizeof(ResourceNode));
	//node->id = res->id;
	pthread_mutex_lock(&resources_mutex);
	node->next = resources_head;
	resources_head = node;
	pthread_mutex_unlock(&resources_mutex);

        if (req->n_blobs > 0) {
	    fprintf(stderr, "nr_blobs: %d\n", req->n_blobs);
            const struct vaccel_blob **blobs =
                calloc(req->n_blobs, sizeof(struct vaccel_blob *));
            if (!blobs) {
                vaccel__resource__register_request__free_unpacked(req, NULL);
                return -3;
            }

            for (size_t i = 0; i < req->n_blobs; i++) {
                struct vaccel_blob *b = malloc(sizeof(*b));
	    	fprintf(stderr, "i: %d, len: %d, name: %s\n", i, req->blobs[i]->data.len, req->blobs[i]->name);
                vaccel_blob_init_from_buf(b, req->blobs[i]->data.data,
                                          req->blobs[i]->data.len, 0,
                                          req->blobs[i]->name, NULL, 1);
                blobs[i] = b;
            }

            err = vaccel_resource_from_blobs(&node->res, blobs, req->n_blobs,
                                             (vaccel_resource_type_t)req->resource_type);

            for (size_t i = 0; i < req->n_blobs; i++)
                vaccel_blob_release((struct vaccel_blob *)blobs[i]);
            free(blobs);

            if (err)
                goto fail_resource;
        } else if (req->n_paths > 0) {
	    fprintf(stderr, "nr_paths: %d %s, req->resource_type:%d\n", req->n_paths, req->paths[0], req->resource_type);
            err = vaccel_resource_init(&node->res, req->paths[0],
                                            //req->n_paths,
                                            (vaccel_resource_type_t)req->resource_type);
            if (err)
                goto fail_resource;
        } else {
            err = -4;
            goto fail_resource;
        }
	res = &node->res;
    } else {
        pthread_mutex_lock(&resources_mutex);
        ResourceNode *rnode = find_resource_locked(req->resource_id);
        pthread_mutex_unlock(&resources_mutex);
        if (!rnode) {
            err = -5; // Resource not found
            goto fail_resource;
        }
        res = &rnode->res;
    }


    // Register the resource with the session
    err = vaccel_resource_register(res, &sess_node->session);
    if (err)
        goto fail_resource;

    // Prepare response
    Vaccel__Resource__RegisterResponse resp = VACCEL__RESOURCE__REGISTER_RESPONSE__INIT;
    resp.resource_id = res->id;

    *resp_size = vaccel__resource__register_response__get_packed_size(&resp);
    *resp_buf = malloc(*resp_size);
    if (!*resp_buf) {
        err = -6;
        goto fail_resource;
    }

    vaccel__resource__register_response__pack(&resp, *resp_buf);
    vaccel__resource__register_request__free_unpacked(req, NULL);

    struct vaccel_resource *model;

    int ret = vaccel_session_resource_by_type(&sess_node->session, &model,
                                              VACCEL_RESOURCE_MODEL);
    vaccel_debug("ret: %d model->id:%ld, model->type: %d\n", ret, model->id, model->type);

    return 0;

fail_resource:
    if (req->resource_id <= 0 && res)
        vaccel_resource_delete(res);
    vaccel__resource__register_request__free_unpacked(req, NULL);
    return err;
}

int UnregisterResource_Handler(const uint8_t *req_buf, size_t req_size,
                              uint8_t **resp_buf, size_t *resp_size) {
    Vaccel__Resource__UnregisterRequest *req =
        vaccel__resource__unregister_request__unpack(NULL, req_size, req_buf);
    if (!req)
        return -1;

    // Locate the resource
    pthread_mutex_lock(&resources_mutex);
    ResourceNode **prev_ptr = &resources_head;
    ResourceNode *rnode = resources_head;
    while (rnode) {
        if (rnode->id == req->resource_id) break;
        prev_ptr = &rnode->next;
        rnode = rnode->next;
    }
    pthread_mutex_unlock(&resources_mutex);

    if (!rnode) {
        vaccel__resource__unregister_request__free_unpacked(req, NULL);
        return -2; // resource not found
    }

    // Locate the session
    pthread_mutex_lock(&sessions_mutex);
    SessionNode *snode = find_session_node_locked(req->session_id);
    pthread_mutex_unlock(&sessions_mutex);

    if (!snode) {
        vaccel__resource__unregister_request__free_unpacked(req, NULL);
        return -3; // session not found
    }

    // Unregister resource from session
    int err = vaccel_resource_unregister(&rnode->res, &snode->session);
    if (err != 0) {
        vaccel__resource__unregister_request__free_unpacked(req, NULL);
        return err;
    }

    // If refcount 0 or less, remove resource and release
    long refc = vaccel_resource_refcount(&rnode->res);
    if (refc <= 0) {
        pthread_mutex_lock(&resources_mutex);
        *prev_ptr = rnode->next;
        pthread_mutex_unlock(&resources_mutex);

        vaccel_resource_release(&rnode->res);
        //free(rnode->res);
        free(rnode);
    }

    vaccel__resource__unregister_request__free_unpacked(req, NULL);

    // Prepare empty response
    Vaccel__Empty__Empty resp = VACCEL__EMPTY__EMPTY__INIT;
    *resp_size = vaccel__empty__empty__get_packed_size(&resp);
    *resp_buf = malloc(*resp_size);
    if (!*resp_buf)
        return -4;
    vaccel__empty__empty__pack(&resp, *resp_buf);
    return 0;
}

#if 0
// Genop handler
int Genop_Handler(const uint8_t *req_buf, size_t req_size, uint8_t **resp_buf, size_t *resp_size) {
    // Unpack the request protobuf
    Vaccel__Genop__Request *req = vaccel__genop__request__unpack(NULL, req_size, req_buf);
    if (!req)
        return -1;

    // Find the session
    pthread_mutex_lock(&sessions_mutex);
    SessionNode *session_node = find_session_node_locked(req->session_id);
    pthread_mutex_unlock(&sessions_mutex);
    if (!session_node) {
        vaccel__genop__request__free_unpacked(req, NULL);
        return -2; // session not found
    }

    // Initialize input args
    vaccel_args_t read_args = vaccel_args_init(0);
    for (size_t i = 0; i < req->read_args->n_args; i++) {
        const Vaccel__Genop__Arg *arg = req->read_args->args[i];
        void *data = malloc(arg->size);
        memcpy(data, arg->buf, arg->size);
        read_args.add_serial_arg(&read_args, data, (int)arg->size);
        free(data);
    }

    // Initialize output args
    vaccel_args_t write_args = vaccel_args_init(0);
    for (size_t i = 0; i < req->write_args->n_args; i++) {
        const Vaccel__Genop__Arg *arg = req->write_args->args[i];
        void *buffer = malloc(arg->size);
        memset(buffer, 0, arg->size);
        write_args.add_serial_arg(&write_args, buffer, (int)arg->size);
        // We'll free later after the genop
    }

    // Call the genop operation
    int err = vaccel_genop(session_node->session, &read_args, &write_args);
    if (err != 0) {
        // Cleanup input args
        for (size_t i = 0; i < req->read_args->n_args; i++)
            free(read_args.args[i]);
        vaccel_args_deinit(&read_args);
        for (size_t i = 0; i < req->write_args->n_args; i++)
            free(write_args.args[i]);
        vaccel_args_deinit(&write_args);
        vaccel__genop__request__free_unpacked(req, NULL);
        return -3; // genop failed
    }

    // Prepare response
    Vaccel__Genop__Response resp = VACCEL__GENOP__RESPONSE__INIT;
    resp.n_write_args = write_args.n_args;
    resp.args = calloc(write_args.n_args, sizeof(Vaccel__Genop__Arg *));
    for (size_t i = 0; i < write_args.n_args; i++) {
        resp.args[i] = malloc(sizeof(*resp.args[i]));
        vaccel__genop__arg__init(resp.args[i]);
        resp.args[i]->argtype = req->write_args->args[i]->argtype;
        resp.args[i]->size = req->write_args->args[i]->size;
        resp.args[i]->buf.data = malloc(req->write_args->args[i]->size);
        memcpy(resp.args[i]->buf.data, write_args.args[i], req->write_args->args[i]->size);
        resp.args[i]->buf.len = req->write_args->args[i]->size;
    }

    *resp_size = vaccel__genop__response__get_packed_size(&resp);
    *resp_buf = malloc(*resp_size);
    vaccel__genop__response__pack(&resp, *resp_buf);

    // Free input args data buffers
    for (size_t i = 0; i < req->read_args->n_args; i++)
        free(read_args.args[i]);
    vaccel_args_deinit(&read_args);
    for (size_t i = 0; i < req->write_args->n_args; i++)
        free(write_args.args[i]);
    vaccel_args_deinit(&write_args);

    // Free protobuf request
    vaccel__genop__request__free_unpacked(req, NULL);
    // Free response args
    for (size_t i = 0; i < resp.n_write_args; i++)
        free(resp.args[i]);
    free(resp.args);

    return 0;
}
#endif

// CreateSession handler
int CreateSession_Handler(const uint8_t *req_buf, size_t req_size,
                         uint8_t **resp_buf, size_t *resp_size) {
    ProtobufCAllocator *alloc = NULL;  // default allocator
    Vaccel__Session__CreateRequest *req =
        vaccel__session__create_request__unpack(alloc, req_size, req_buf);
    if (!req) return -1; // decode error

    SessionNode *node = malloc(sizeof(SessionNode));
    if (!node) {
        //vaccel_session_release(&session);
        return -3;
    }

    int err = vaccel_session_init(&node->session, req->flags);
    vaccel__session__create_request__free_unpacked(req, alloc);
    if (err != 0) return -2;

    int64_t sess_id = node->session.id;

    node->id = sess_id;

    pthread_mutex_lock(&sessions_mutex);
    node->next = sessions_head;
    sessions_head = node;
    pthread_mutex_unlock(&sessions_mutex);

    Vaccel__Session__CreateResponse resp = VACCEL__SESSION__CREATE_RESPONSE__INIT;
    resp.session_id = sess_id;

    *resp_size = vaccel__session__create_response__get_packed_size(&resp);
    *resp_buf = malloc(*resp_size);
    if (!*resp_buf) return -4;

    vaccel__session__create_response__pack(&resp, *resp_buf);

    return 0;
}

// DestroySession handler
int DestroySession_Handler(const uint8_t *req_buf, size_t req_size) {
    ProtobufCAllocator *alloc = NULL;  // default allocator
    Vaccel__Session__DestroyRequest *req =
        vaccel__session__destroy_request__unpack(alloc, req_size, req_buf);
    if (!req) return -1; // decode error

    pthread_mutex_lock(&sessions_mutex);
    SessionNode **cur = &sessions_head;
    while (*cur) {
        if ((*cur)->id == req->session_id) {
            vaccel_session_release(&(*cur)->session);
            SessionNode *to_free = *cur;
            *cur = (*cur)->next;
            free(to_free);
            pthread_mutex_unlock(&sessions_mutex);
            vaccel__session__destroy_request__free_unpacked(req, alloc);
            return 0;
        }
        cur = &(*cur)->next;
    }
    pthread_mutex_unlock(&sessions_mutex);

    vaccel__session__destroy_request__free_unpacked(req, alloc);
    return -2; // session not found
}

// UpdateSession handler
int UpdateSession_Handler(const uint8_t *req_buf, size_t req_size) {
    ProtobufCAllocator *alloc = NULL;  // default allocator
    Vaccel__Session__UpdateRequest *req =
        vaccel__session__update_request__unpack(alloc, req_size, req_buf);
    if (!req) return -1; // decode error

    pthread_mutex_lock(&sessions_mutex);
    SessionNode *node = find_session_node_locked(req->session_id);
    if (!node) {
        pthread_mutex_unlock(&sessions_mutex);
        vaccel__session__update_request__free_unpacked(req, alloc);
        return -2; // session not found
    }

    // Call vaccel update on the session
    int err = vaccel_session_update(&node->session, req->flags);
    pthread_mutex_unlock(&sessions_mutex);

    vaccel__session__update_request__free_unpacked(req, alloc);
    return (err == 0) ? 0 : -3; // error code mapping
}

#include "image.pb-c.h"
#include <stdlib.h>
#include <string.h>

// Assume vaccel_ImageClassification returns a malloc'ed string you free later

int ImageClassification_Handler(const uint8_t *req_buf, size_t req_size,
                               uint8_t **resp_buf, size_t *resp_size) {
    ProtobufCAllocator *allocator = NULL; // Use default allocator
    Vaccel__Image__Request *req = vaccel__image__request__unpack(allocator, req_size, req_buf);
    if (!req) {
        return -1; // Bad request / decode error
    }

    Vaccel__Image__Response resp;
    vaccel__image__response__init(&resp);

    // Look up session based on req->session_id, assume get_session function available
    SessionNode *node = find_session_node_locked(req->session_id);
    struct vaccel_session *session = &node->session;
    if (!session) {
        // Session invalid, respond with empty tags field
        resp.tags.data = NULL;
        resp.tags.len = 0;
        goto encode;
    }

    // Call vaccel API, assume it returns malloc'ed NULL-terminated string of tags
    char tags[256];
    char image_name[256];
    fprintf(stderr, "Would call Image Classify\n");
#if 1
    int ret = vaccel_image_classification(session, req->image.data, tags, image_name, req->image.len, sizeof(tags), sizeof(image_name));
    fprintf(stderr, "ret: %d tags: %s\n", ret, tags);
#endif
    struct vaccel_resource *model;

    ret = vaccel_session_resource_by_type(session, &model,
                                              VACCEL_RESOURCE_MODEL);
    vaccel_debug("ret: %d model->id:%ld, model->type: %d\n", ret, model->id, model->type);
    if (tags) {
        size_t tags_len = strlen(tags);
        resp.tags.data = (uint8_t *)malloc(tags_len);
        memcpy(resp.tags.data, tags, tags_len);
        resp.tags.len = tags_len;
        //free(tags);
    } else {
        resp.tags.data = NULL;
        resp.tags.len = 0;
    }

encode:
    vaccel__image__request__free_unpacked(req, allocator);

    // Pre-allocate buffer for encoded response
    *resp_size = vaccel__image__response__get_packed_size(&resp);
    *resp_buf = (uint8_t *)malloc(*resp_size);
    if (!*resp_buf) {
        if (resp.tags.data)
            free(resp.tags.data);
        return -2; // Memory error
    }

    vaccel__image__response__pack(&resp, *resp_buf);

    if (resp.tags.data)
        free(resp.tags.data);

    return 0;
}

