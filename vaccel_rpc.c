#include "vaccel_rpc.h"
#include "twirp_client_util.h"
#include "prof.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct prof_region create_session_client_stats = PROF_REGION_INIT("create_session_client");
static struct prof_region create_session_transport_plus_server_stats = PROF_REGION_INIT("create_session_transport_plus_server");

int create_session(uint32_t flags, int64_t *session_id) {
	prof_region_start(&create_session_client_stats);

	Vaccel__Session__CreateRequest request = VACCEL__SESSION__CREATE_REQUEST__INIT;
	request.flags = flags;

	size_t packed_request_size = vaccel__session__create_request__get_packed_size(&request);
	uint8_t *packed_request = malloc(packed_request_size);
	vaccel__session__create_request__pack(&request, packed_request);

	struct response_data packed_response = {0};
	int result = twirp_request("CreateSession", &create_session_transport_plus_server_stats,  packed_request, packed_request_size, &packed_response);
	free(packed_request);

	if (result != 0) {
		free(packed_response.data);
		return result; // Error during the request
	}

	Vaccel__Session__CreateResponse *response =
		vaccel__session__create_response__unpack(NULL, packed_response.size, (uint8_t *)packed_response.data);

	if (!response) {
		free(packed_response.data);
		return -1; // Failed to unpack response
	}

	*session_id = response->session_id;
	vaccel__session__create_response__free_unpacked(response, NULL);
	free(packed_response.data);

	prof_region_stop(&create_session_client_stats);

	return result; // Success
}

static struct prof_region update_session_client_stats = PROF_REGION_INIT("update_session_client");
static struct prof_region update_session_transport_plus_server_stats = PROF_REGION_INIT("update_session_transport_plus_server");

int update_session(int64_t session_id, uint32_t flags) {
	prof_region_start(&update_session_client_stats);

	Vaccel__Session__UpdateRequest request = VACCEL__SESSION__UPDATE_REQUEST__INIT;
	request.session_id = session_id;
	request.flags = flags;

	size_t packed_request_size = vaccel__session__update_request__get_packed_size(&request);
	uint8_t *packed_request = malloc(packed_request_size);
	vaccel__session__update_request__pack(&request, packed_request);

	struct response_data packed_response = {0};
	int result = twirp_request("UpdateSession", &update_session_transport_plus_server_stats, packed_request, packed_request_size, &packed_response);
	
	free(packed_request);
	free(packed_response.data);

	prof_region_stop(&update_session_client_stats);

	return result; // Success
}

static struct prof_region destroy_session_client_stats = PROF_REGION_INIT("destroy_session_client");
static struct prof_region destroy_session_transport_plus_server_stats = PROF_REGION_INIT("destroy_session_transport_plus_server");

int destroy_session(int64_t session_id) {
	prof_region_start(&destroy_session_client_stats);

	Vaccel__Session__DestroyRequest request = VACCEL__SESSION__DESTROY_REQUEST__INIT;
	request.session_id = session_id;

	size_t packed_request_size = vaccel__session__destroy_request__get_packed_size(&request);
	uint8_t *packed_request = malloc(packed_request_size);
	vaccel__session__destroy_request__pack(&request, packed_request);

	struct response_data packed_response = {0};
	int result = twirp_request("DestroySession", &destroy_session_transport_plus_server_stats, packed_request, packed_request_size, &packed_response);

	free(packed_request);
	free(packed_response.data);

	prof_region_stop(&destroy_session_client_stats);

	return result;
}

int add_blob(Vaccel__Resource__Blob ***blobs, size_t *n_blobs,
	uint32_t type, const char *name, const uint8_t *data, uint32_t size) {
	if (!blobs || !n_blobs || !data || size == 0) {
		return -1; // Invalid parameters
	}

	Vaccel__Resource__Blob *blob = malloc(sizeof(Vaccel__Resource__Blob));
	if (!blob) {
		return -1; // Memory allocation failure
	}

	vaccel__resource__blob__init(blob);
	blob->type_ = type;
	blob->name = (char *) name;
	if (!blob->name) {
		free(blob);
		return -1; // Memory allocation failure
	}
	blob->data.data = (uint8_t *)data;
	blob->data.len = size;
	blob->size = size;

	// Add the blob to the array
	Vaccel__Resource__Blob **new_blobs = realloc(*blobs, (*n_blobs + 1) * sizeof(Vaccel__Resource__Blob *));
	if (!*new_blobs) {
		free(blob);
		return -1; // Memory allocation failure
	}

	new_blobs[*n_blobs] = blob;
	*blobs = new_blobs;
	(*n_blobs)++;

	return 0; // Success
}

int delete_blobs(Vaccel__Resource__Blob ***blobs, size_t *n_blobs) {
	if (!blobs || !n_blobs || *n_blobs == 0) {
		return -1; // Invalid parameters
	}

	for (size_t i = 0; i < *n_blobs; i++) {
		free((*blobs)[i]);
	}
	free(*blobs);
	*blobs = NULL;
	*n_blobs = 0;

	return 0; // Success
}

static struct prof_region register_resource_client_stats = PROF_REGION_INIT("register_resource_client");
static struct prof_region register_resource_transport_plus_server_stats = PROF_REGION_INIT("register_resource_transport_plus_server");

int register_resource(char **paths, size_t n_paths, Vaccel__Resource__Blob **blobs, size_t n_blobs, uint32_t resource_type, int64_t *resource_id, int64_t session_id)  {
	prof_region_start(&register_resource_client_stats);
	
	Vaccel__Resource__RegisterRequest request = VACCEL__RESOURCE__REGISTER_REQUEST__INIT;
	request.n_paths = n_paths;
	request.paths = paths;
	request.n_blobs = n_blobs;
	request.blobs = blobs;
	request.resource_type = resource_type;
	request.session_id = session_id;

	size_t packed_request_size = vaccel__resource__register_request__get_packed_size(&request);
	uint8_t *packed_request = malloc(packed_request_size);
	vaccel__resource__register_request__pack(&request, packed_request);

	struct response_data packed_response = {0};
	int result = twirp_request("RegisterResource", &register_resource_transport_plus_server_stats, packed_request, packed_request_size, &packed_response);
	free(packed_request);

	if (result != 0) {
		free(packed_response.data);
		return result; // Error during the request
	}

	Vaccel__Resource__RegisterResponse *response =
		vaccel__resource__register_response__unpack(NULL, packed_response.size, (uint8_t *)packed_response.data);
	
	if (!response) {
		free(packed_response.data);
		return -1; // Failed to unpack response
	}

	*resource_id = response->resource_id;
	vaccel__resource__register_response__free_unpacked(response, NULL);
	free(packed_response.data);

	prof_region_stop(&register_resource_client_stats);

	return result; // Success
}

static struct prof_region unregister_resource_client_stats = PROF_REGION_INIT("unregister_resource_client");
static struct prof_region unregister_resource_transport_plus_server_stats = PROF_REGION_INIT("unregister_resource_transport_plus_server");

int unregister_resource(int64_t session_id, int64_t resource_id) {
	prof_region_start(&unregister_resource_client_stats);

	Vaccel__Resource__UnregisterRequest request = VACCEL__RESOURCE__UNREGISTER_REQUEST__INIT;
	request.session_id = session_id;
	request.resource_id = resource_id;

	// Serialize the request
	size_t packed_request_size = vaccel__resource__unregister_request__get_packed_size(&request);
	uint8_t *packed_request = malloc(packed_request_size);
	vaccel__resource__unregister_request__pack(&request, packed_request);

	// Send the request
	struct response_data packed_response = {0};
	int result = twirp_request("UnregisterResource", &unregister_resource_transport_plus_server_stats, packed_request, packed_request_size, &packed_response);
	
	free(packed_request);
	free(packed_response.data);

	prof_region_stop(&unregister_resource_client_stats);

	return result;
}

static struct prof_region image_classification_client_stats = PROF_REGION_INIT("image_classification_client");
static struct prof_region image_classification_client_pack_stats = PROF_REGION_INIT("image_classification_client_pack");
static struct prof_region image_classification_transport_plus_server_stats = PROF_REGION_INIT("image_classification_transport_plus_server");

int image_classification(int64_t session_id, const uint8_t *image, size_t image_size, char **label_buf) {
	prof_region_start(&image_classification_client_stats);

	prof_region_start(&image_classification_client_pack_stats);
	Vaccel__Image__Request request = VACCEL__IMAGE__REQUEST__INIT;
	request.session_id = session_id;
	request.image.data = (uint8_t *)image;
	request.image.len = image_size;

	size_t packed_request_size = vaccel__image__request__get_packed_size(&request);
	uint8_t *packed_request = malloc(packed_request_size);
	vaccel__image__request__pack(&request, packed_request);
	prof_region_stop(&image_classification_client_pack_stats);

	struct response_data packed_response = {0};
	int result = twirp_request("ImageClassification", &image_classification_transport_plus_server_stats, packed_request, packed_request_size, &packed_response);
	free(packed_request);

	if (result != 0) {
		free(packed_response.data);
		return result; // Error during the request
	}

	Vaccel__Image__Response *response =
		vaccel__image__response__unpack(NULL, packed_response.size, (uint8_t *)packed_response.data);

	if (!response) {
		free(packed_response.data);
		return -1; // Failed to unpack response
	}

	// Safely copy label if present
	if (response->tags.data) {
		*label_buf = malloc(response->tags.len + 1);
		if (*label_buf) {
			memcpy(*label_buf, response->tags.data, response->tags.len);
			(*label_buf)[response->tags.len] = '\0';
		}
	} else {
		*label_buf = malloc(1);
		*label_buf[0] = '\0';
	}
	
	vaccel__image__response__free_unpacked(response, NULL);
	free(packed_response.data);

	prof_region_stop(&image_classification_client_stats);

	return result;
}

int add_arg(Vaccel__Genop__Arg ***args, size_t *n_args,
	uint32_t argtype, const uint8_t *buf, uint32_t size) {
	if (!args || !n_args || !buf || size == 0) {
		return -1;
	}

	// Allocate new Vaccel__Arg
	Vaccel__Genop__Arg *arg = malloc(sizeof(Vaccel__Genop__Arg));
	if (!arg) {
		return -1;
	}

	vaccel__genop__arg__init(arg);
	arg->argtype = argtype;
	arg->size = size;
	arg->buf.len = size;
	arg->buf.data = (uint8_t *)buf;
	if (!arg->buf.data) {
		free(arg);
		return -1;
	}

	// Reallocate args array to fit one more
	Vaccel__Genop__Arg **new_args = realloc(*args, (*n_args + 1) * sizeof(Vaccel__Genop__Arg *));
	if (!new_args) {
		free(arg);
		return -1;
	}

	new_args[*n_args] = arg;
	*args = new_args;
	(*n_args)++;

	return 0;
}

int delete_args(Vaccel__Genop__Arg ***args, size_t *n_args) {
	if (!args || !n_args || *n_args == 0) {
		return -1; // Invalid parameters
	}

	for (size_t i = 0; i < *n_args; i++) {
		free((*args)[i]);
	}
	free(*args);
	*args = NULL;
	*n_args = 0;

	return 0; // Success
}

static struct prof_region genop_client_stats = PROF_REGION_INIT("genop_client");
static struct prof_region genop_transport_plus_server_stats = PROF_REGION_INIT("genop_transport_plus_server");

int genop(int64_t session_id, Vaccel__Genop__Arg **read_args, size_t n_read_args,
		  Vaccel__Genop__Arg **write_args, size_t n_write_args) {
	prof_region_start(&genop_client_stats);

	Vaccel__Genop__Request request = VACCEL__GENOP__REQUEST__INIT;
	request.session_id = session_id;
	request.n_read_args = n_read_args;
	request.read_args = read_args;
	request.n_write_args = n_write_args;
	request.write_args = write_args;

	size_t packed_request_size = vaccel__genop__request__get_packed_size(&request);
	uint8_t *packed_request = malloc(packed_request_size);
	if (!packed_request) {
		return -1; // Memory allocation failure
	}

	vaccel__genop__request__pack(&request, packed_request);

	struct response_data packed_response = {0};
	int result = twirp_request("Genop", &genop_transport_plus_server_stats, packed_request, packed_request_size, &packed_response);
	free(packed_request);

	if (result != 0) {
		free(packed_response.data);
		return result; // Error during the request
	}

	Vaccel__Genop__Response *response =
		vaccel__genop__response__unpack(NULL, packed_response.size, (uint8_t *)packed_response.data);
	
	if (!response) {
		free(packed_response.data);
		return -1;
	}
	
	for (size_t i = 0; i < response->n_write_args; i++) {
		if (i < n_write_args && write_args[i]) {
			write_args[i]->buf.len = response->write_args[i]->buf.len;
			// write_args[i]->buf.data = malloc(write_args[i]->buf.len);
			if (write_args[i]->buf.data) {
				memcpy(write_args[i]->buf.data, response->write_args[i]->buf.data, write_args[i]->buf.len);
			}
		}
	}
	vaccel__genop__response__free_unpacked(response, NULL);

	free(packed_response.data);

	prof_region_stop(&genop_client_stats);
	
	return result;
}

static struct prof_region tf_model_load_client_stats = PROF_REGION_INIT("tf_model_load_client");
static struct prof_region tf_model_load_transport_plus_server_stats = PROF_REGION_INIT("tf_model_load_transport_plus_server");

int tf_model_load(int64_t session_id, int64_t model_id, uint8_t *code, char **msg) {
	prof_region_start(&tf_model_load_client_stats);

	Vaccel__Tf__ModelLoadRequest request = VACCEL__TF__MODEL_LOAD_REQUEST__INIT;
	request.session_id = session_id;
	request.model_id = model_id;

	size_t packed_request_size = vaccel__tf__model_load_request__get_packed_size(&request);
	uint8_t *packed_request = malloc(packed_request_size);
	if (!packed_request) {
		return -1; // Memory allocation failure
	}

	vaccel__tf__model_load_request__pack(&request, packed_request);

	struct response_data packed_response = {0};
	int result = twirp_request("TensorflowModelLoad", &tf_model_load_transport_plus_server_stats, packed_request, packed_request_size, &packed_response);
	free(packed_request);

	if (result != 0) {
		free(packed_response.data);
		return result; // Error during the request
	}

	Vaccel__Tf__ModelLoadResponse *response =
		vaccel__tf__model_load_response__unpack(NULL, packed_response.size, (uint8_t *)packed_response.data);
	
	if (!response) {
		free(packed_response.data);
		return -1; // Failed to unpack response
	}

	if (response->status) {
		if (msg) {
			*msg = strdup(response->status->message);
		}
		*code = (uint8_t) response->status->code;
	} else {
		if (msg) {
			*msg = NULL;
		}
		*code = 0;
	}

	vaccel__tf__model_load_response__free_unpacked(response, NULL);
	free(packed_response.data);

	prof_region_stop(&tf_model_load_client_stats);
	
	return result;
}

static struct prof_region tf_model_unload_client_stats = PROF_REGION_INIT("tf_model_unload_client");
static struct prof_region tf_model_unload_transport_plus_server_stats = PROF_REGION_INIT("tf_model_unload_transport_plus_server");

int tf_model_unload(int64_t session_id, int64_t model_id, uint8_t *code, char **msg) {
	prof_region_start(&tf_model_unload_client_stats);

	Vaccel__Tf__ModelUnloadRequest request = VACCEL__TF__MODEL_UNLOAD_REQUEST__INIT;
	request.session_id = session_id;
	request.model_id = model_id;

	size_t packed_request_size = vaccel__tf__model_unload_request__get_packed_size(&request);
	uint8_t *packed_request = malloc(packed_request_size);
	if (!packed_request) {
		return -1; // Memory allocation failure
	}

	vaccel__tf__model_unload_request__pack(&request, packed_request);

	struct response_data packed_response = {0};
	int result = twirp_request("TensorflowModelUnload", &tf_model_unload_transport_plus_server_stats, packed_request, packed_request_size, &packed_response);
	free(packed_request);

	if (result != 0) {
		free(packed_response.data);
		return result; // Error during the request
	}

	Vaccel__Tf__ModelUnloadResponse *response =
		vaccel__tf__model_unload_response__unpack(NULL, packed_response.size, (uint8_t *)packed_response.data);
	
	if (!response) {
		free(packed_response.data);
		return -1; // Failed to unpack response
	}

	if (response->status) {
		if (msg) {
			*msg = strdup(response->status->message);
		}
		*code = (uint8_t) response->status->code;
	} else {
		if (msg) {
			*msg = NULL;
		}
		*code = 0;
	}

	vaccel__tf__model_unload_response__free_unpacked(response, NULL);
	free(packed_response.data);

	prof_region_stop(&tf_model_unload_client_stats);

	return result;
}

int add_tf_node(Vaccel__Tf__Node ***nodes, size_t *n_nodes, const char *name, int id) {
	if (!nodes || !n_nodes || !name) {
		return -1; // Invalid parameters
	}

	Vaccel__Tf__Node *node = malloc(sizeof(Vaccel__Tf__Node));
	if (!node) {
		return -1; // Memory allocation failure
	}

	vaccel__tf__node__init(node);
	node->name = (char *)name;
	node->id = id;

	// Add the node to the array
	Vaccel__Tf__Node **new_nodes = realloc(*nodes, (*n_nodes + 1) * sizeof(Vaccel__Tf__Node *));
	if (!new_nodes) {
		free(node);
		return -1; // Memory allocation failure
	}

	new_nodes[*n_nodes] = node;
	*nodes = new_nodes;
	(*n_nodes)++;

	return 0; // Success
}

int delete_tf_nodes(Vaccel__Tf__Node ***nodes, size_t *n_nodes) {
	if (!nodes || !n_nodes || *n_nodes == 0) {
		return -1; // Invalid parameters
	}

	for (size_t i = 0; i < *n_nodes; i++) {
		free((*nodes)[i]);
	}
	free(*nodes);
	*nodes = NULL;
	*n_nodes = 0;

	return 0; // Success
}

int add_tf_tensor(Vaccel__Tf__Tensor ***tensors, size_t *n_tensors,
					const uint8_t *data, size_t data_size, int64_t *dims, size_t n_dims, int type) {
	if (!tensors || !n_tensors || !data || data_size == 0 || !dims || n_dims == 0) {
		return -1; // Invalid parameters
	}

	Vaccel__Tf__Tensor *tensor = malloc(sizeof(Vaccel__Tf__Tensor));
	if (!tensor) {
		return -1; // Memory allocation failure
	}

	vaccel__tf__tensor__init(tensor);
	tensor->data.data = (uint8_t *)data;
	tensor->data.len = data_size;
	tensor->n_dims = n_dims;
	tensor->dims = dims;
	tensor->type = type;

	// Add the tensor to the array
	Vaccel__Tf__Tensor **new_tensors = realloc(*tensors, (*n_tensors + 1) * sizeof(Vaccel__Tf__Tensor *));
	if (!new_tensors) {
		free(tensor);
		return -1; // Memory allocation failure
	}

	new_tensors[*n_tensors] = tensor;
	*tensors = new_tensors;
	(*n_tensors)++;

	return 0; // Success
}

int delete_tf_tensors(Vaccel__Tf__Tensor ***tensors, size_t *n_tensors) {
	if (!tensors || !n_tensors || *n_tensors == 0) {
		return -1; // Invalid parameters
	}

	for (size_t i = 0; i < *n_tensors; i++) {
		free((*tensors)[i]);
	}
	free(*tensors);
	*tensors = NULL;
	*n_tensors = 0;

	return 0; // Success
}

static struct prof_region tf_model_run_client_stats = PROF_REGION_INIT("tf_model_run_client");
static struct prof_region tf_model_run_transport_plus_server_stats = PROF_REGION_INIT("tf_model_run_transport_plus_server");

int tf_model_run(int64_t session_id, int64_t model_id, void *run_options, size_t run_options_size,
				Vaccel__Tf__Node **in_nodes, size_t n_in_nodes,
				Vaccel__Tf__Node **out_nodes, size_t n_out_nodes,
				Vaccel__Tf__Tensor **in_tensors, size_t n_in_tensors,
				Vaccel__Tf__Tensor ***out_tensors, size_t *n_out_tensors,
				uint8_t *code, char **msg) {
	prof_region_start(&tf_model_run_client_stats);

	Vaccel__Tf__ModelRunRequest request = VACCEL__TF__MODEL_RUN_REQUEST__INIT;
	request.session_id = session_id;
	request.model_id = model_id;
	request.run_options.data = (uint8_t *)run_options;
	request.run_options.len = run_options_size;
	request.n_in_nodes = n_in_nodes;
	request.in_nodes = in_nodes;
	request.n_out_nodes = n_out_nodes;
	request.out_nodes = out_nodes;
	request.n_in_tensors = n_in_tensors;
	request.in_tensors = in_tensors;

	size_t packed_request_size = vaccel__tf__model_run_request__get_packed_size(&request);
	uint8_t *packed_request = malloc(packed_request_size);
	if (!packed_request) {
		return -1; // Memory allocation failure
	}

	vaccel__tf__model_run_request__pack(&request, packed_request);

	struct response_data packed_response = {0};
	int result = twirp_request("TensorflowModelRun", &tf_model_run_transport_plus_server_stats, packed_request, packed_request_size, &packed_response);
	free(packed_request);

	if (result != 0) {
		free(packed_response.data);
		return result; // Error during the request
	}

	Vaccel__Tf__ModelRunResponse *response =
		vaccel__tf__model_run_response__unpack(NULL, packed_response.size, (uint8_t *)packed_response.data);
	
	if (!response) {
		free(packed_response.data);
		return -1; // Failed to unpack response
	}

	if (response->status) {
		if (msg) {
			*msg = strdup(response->status->message);
		}
		*code = (uint8_t) response->status->code;
	} else {
		if (msg) {
			*msg = NULL;
		}
		*code = 0;
	}

	if (response->out_tensors) {
		*n_out_tensors = response->n_out_tensors;
		*out_tensors = malloc(response->n_out_tensors * sizeof(Vaccel__Tf__Tensor *));
		if (!*out_tensors) {
			free(packed_response.data);
			return -1; // Memory allocation failure
		}

		for (size_t i = 0; i < response->n_out_tensors; i++) {
			(*out_tensors)[i] = malloc(sizeof(Vaccel__Tf__Tensor));
			if (!(*out_tensors)[i]) {
				free(packed_response.data);
				return -1; // Memory allocation failure
			}
			vaccel__tf__tensor__init((*out_tensors)[i]);

			(*out_tensors)[i]->data.len = response->out_tensors[i]->data.len;
			(*out_tensors)[i]->data.data = malloc(response->out_tensors[i]->data.len);
			if (!(*out_tensors)[i]->data.data) {
				free(packed_response.data);
				return -1; // Memory allocation failure
			}
			memcpy((*out_tensors)[i]->data.data, response->out_tensors[i]->data.data, response->out_tensors[i]->data.len);
			
			
			(*out_tensors)[i]->n_dims = response->out_tensors[i]->n_dims;
			(*out_tensors)[i]->dims = malloc(response->out_tensors[i]->n_dims * sizeof(int64_t));
			if (!(*out_tensors)[i]->dims) {
				free(packed_response.data);
				return -1; // Memory allocation failure
			}
			
			for (size_t j = 0; j < response->out_tensors[i]->n_dims; j++) {
				(*out_tensors)[i]->dims[j] = response->out_tensors[i]->dims[j];
			}
			
			(*out_tensors)[i]->type = response->out_tensors[i]->type;
		}
	} else {
		*n_out_tensors = 0;
		*out_tensors = NULL;
	}

	vaccel__tf__model_run_response__free_unpacked(response, NULL);
	free(packed_response.data);

	prof_region_stop(&tf_model_run_client_stats);

	return result; // Success
}

static struct prof_region tflite_model_load_client_stats = PROF_REGION_INIT("tflite_model_load_client");
static struct prof_region tflite_model_load_transport_plus_server_stats = PROF_REGION_INIT("tflite_model_load_transport_plus_server");

int tflite_model_load(int64_t session_id, int64_t model_id) {
	prof_region_start(&tflite_model_load_client_stats);

	Vaccel__Tflite__ModelLoadRequest request = VACCEL__TFLITE__MODEL_LOAD_REQUEST__INIT;
	request.session_id = session_id;
	request.model_id = model_id;

	size_t packed_request_size = vaccel__tflite__model_load_request__get_packed_size(&request);
	uint8_t *packed_request = malloc(packed_request_size);
	if (!packed_request) {
		return -1; // Memory allocation failure
	}

	vaccel__tflite__model_load_request__pack(&request, packed_request);

	struct response_data packed_response = {0};
	int result = twirp_request("TensorflowLiteModelLoad", &tflite_model_load_transport_plus_server_stats, packed_request, packed_request_size, &packed_response);

	free(packed_request);	
	free(packed_response.data);

	prof_region_stop(&tflite_model_load_client_stats);

	return result; // Success
}

static struct prof_region tflite_model_unload_client_stats = PROF_REGION_INIT("tflite_model_unload_client");
static struct prof_region tflite_model_unload_transport_plus_server_stats = PROF_REGION_INIT("tflite_model_unload_transport_plus_server");

int tflite_model_unload(int64_t session_id, int64_t model_id) {
	prof_region_start(&tflite_model_unload_client_stats);

	Vaccel__Tflite__ModelUnloadRequest request = VACCEL__TFLITE__MODEL_UNLOAD_REQUEST__INIT;
	request.session_id = session_id;
	request.model_id = model_id;

	size_t packed_request_size = vaccel__tflite__model_unload_request__get_packed_size(&request);
	uint8_t *packed_request = malloc(packed_request_size);
	if (!packed_request) {
		return -1; // Memory allocation failure
	}

	vaccel__tflite__model_unload_request__pack(&request, packed_request);

	struct response_data packed_response = {0};
	int result = twirp_request("TensorflowLiteModelUnload", &tflite_model_unload_transport_plus_server_stats, packed_request, packed_request_size, &packed_response);

	free(packed_request);
	free(packed_response.data);

	prof_region_stop(&tflite_model_unload_client_stats);

	return result; // Success
}

int add_tflite_tensor(Vaccel__Tflite__Tensor ***tensors, size_t *n_tensors,
					  const uint8_t *data, size_t data_size, int32_t *dims, size_t n_dims, int type) {
	if (!tensors || !n_tensors || !data || data_size == 0 || !dims || n_dims == 0) {
		return -1; // Invalid parameters
	}

	Vaccel__Tflite__Tensor *tensor = malloc(sizeof(Vaccel__Tflite__Tensor));
	if (!tensor) {
		return -1; // Memory allocation failure
	}

	vaccel__tflite__tensor__init(tensor);
	tensor->data.data = (uint8_t *)data;
	tensor->data.len = data_size;
	tensor->n_dims = n_dims;
	tensor->dims = dims;
	tensor->type = type;

	// Add the tensor to the array
	Vaccel__Tflite__Tensor **new_tensors = realloc(*tensors, (*n_tensors + 1) * sizeof(Vaccel__Tflite__Tensor *));
	if (!new_tensors) {
		free(tensor);
		return -1; // Memory allocation failure
	}

	new_tensors[*n_tensors] = tensor;
	*tensors = new_tensors;
	(*n_tensors)++;

	return 0; // Success
}

int delete_tflite_tensors(Vaccel__Tflite__Tensor ***tensors, size_t *n_tensors) {
	if (!tensors || !n_tensors || *n_tensors == 0) {
		return -1; // Invalid parameters
	}

	for (size_t i = 0; i < *n_tensors; i++) {
		free((*tensors)[i]);
	}
	free(*tensors);
	*tensors = NULL;
	*n_tensors = 0;

	return 0; // Success
}

static struct prof_region tflite_model_run_client_stats = PROF_REGION_INIT("tflite_model_run_client");
static struct prof_region tflite_model_run_transport_plus_server_stats = PROF_REGION_INIT("tflite_model_run_transport_plus_server");

int tflite_model_run(int64_t session_id, int64_t model_id,
					 Vaccel__Tflite__Tensor **in_tensors, size_t n_in_tensors,
					 Vaccel__Tflite__Tensor ***out_tensors, size_t n_out_tensors,
					 uint8_t *code, char **msg) {
	prof_region_start(&tflite_model_run_client_stats);

	Vaccel__Tflite__ModelRunRequest request = VACCEL__TFLITE__MODEL_RUN_REQUEST__INIT;
	request.session_id = session_id;
	request.model_id = model_id;
	request.n_in_tensors = n_in_tensors;
	request.in_tensors = in_tensors;
	request.nr_out_tensors = n_out_tensors;

	size_t packed_request_size = vaccel__tflite__model_run_request__get_packed_size(&request);
	uint8_t *packed_request = malloc(packed_request_size);
	if (!packed_request) {
		return -1; // Memory allocation failure
	}

	vaccel__tflite__model_run_request__pack(&request, packed_request);

	struct response_data packed_response = {0};
	int result = twirp_request("TensorflowLiteModelRun", &tflite_model_run_transport_plus_server_stats, packed_request, packed_request_size, &packed_response);
	free(packed_request);

	if (result != 0) {
		free(packed_response.data);
		return result; // Error during the request
	}

	Vaccel__Tflite__ModelRunResponse *response =
		vaccel__tflite__model_run_response__unpack(NULL, packed_response.size, (uint8_t *)packed_response.data);
	
	if (!response) {
		free(packed_response.data);
		return -1; // Failed to unpack response
	}

	*msg = NULL;
	if (response->status) {
		*code = (uint8_t) response->status->code;
	} else {
		*code = 0;
	}

	if (response->out_tensors) {
		if (n_out_tensors != response->n_out_tensors) {
			free(packed_response.data);
			return -1; // Mismatch in number of output tensors
		}

		*out_tensors = malloc(response->n_out_tensors * sizeof(Vaccel__Tflite__Tensor *));
		if (!*out_tensors) {
			free(packed_response.data);
			return -1; // Memory allocation failure
		}
		for (size_t i = 0; i < response->n_out_tensors; i++) {
			(*out_tensors)[i] = malloc(sizeof(Vaccel__Tflite__Tensor));
			if (!(*out_tensors)[i]) {
				free(packed_response.data);
				return -1; // Memory allocation failure
			}
			vaccel__tflite__tensor__init((*out_tensors)[i]);

			(*out_tensors)[i]->data.len = response->out_tensors[i]->data.len;
			(*out_tensors)[i]->data.data = malloc(response->out_tensors[i]->data.len);
			if (!(*out_tensors)[i]->data.data) {
				free(packed_response.data);
				return -1; // Memory allocation failure
			}
			memcpy((*out_tensors)[i]->data.data, response->out_tensors[i]->data.data, response->out_tensors[i]->data.len);
			
			(*out_tensors)[i]->n_dims = response->out_tensors[i]->n_dims;
			(*out_tensors)[i]->dims = malloc(response->out_tensors[i]->n_dims * sizeof(int32_t));
			if (!(*out_tensors)[i]->dims) {
				free(packed_response.data);
				return -1; // Memory allocation failure
			}
			
			for (size_t j = 0; j < response->out_tensors[i]->n_dims; j++) {
				(*out_tensors)[i]->dims[j] = response->out_tensors[i]->dims[j];
			}
			
			(*out_tensors)[i]->type = response->out_tensors[i]->type;
		}
	} else {
		*out_tensors = NULL;
	}

	vaccel__tflite__model_run_response__free_unpacked(response, NULL);
	free(packed_response.data);

	prof_region_stop(&tflite_model_run_client_stats);

	return result; // Success
}

static struct prof_region torch_model_load_client_stats = PROF_REGION_INIT("torch_model_load_client");
static struct prof_region torch_model_load_transport_plus_server_stats = PROF_REGION_INIT("torch_model_load_transport_plus_server");

int torch_model_load(int64_t session_id, int64_t model_id) {
	prof_region_start(&torch_model_load_client_stats);

	Vaccel__Torch__ModelLoadRequest request = VACCEL__TORCH__MODEL_LOAD_REQUEST__INIT;
	request.session_id = session_id;
	request.model_id = model_id;

	size_t packed_request_size = vaccel__torch__model_load_request__get_packed_size(&request);
	uint8_t *packed_request = malloc(packed_request_size);
	if (!packed_request) {
		return -1; // Memory allocation failure
	}

	vaccel__torch__model_load_request__pack(&request, packed_request);

	struct response_data packed_response = {0};
	int result = twirp_request("TorchModelLoad", &torch_model_load_transport_plus_server_stats, packed_request, packed_request_size, &packed_response);
	
	free(packed_request);
	free(packed_response.data);

	prof_region_stop(&torch_model_load_client_stats);
	return result; // Success
}

int add_torch_tensor(Vaccel__Torch__Tensor ***tensors, size_t *n_tensors,
					  const uint8_t *data, size_t data_size, int64_t *dims, size_t n_dims, int type) {
	if (!tensors || !n_tensors || !data || data_size == 0 || !dims || n_dims == 0) {
		return -1; // Invalid parameters
	}

	Vaccel__Torch__Tensor *tensor = malloc(sizeof(Vaccel__Torch__Tensor));
	if (!tensor) {
		return -1; // Memory allocation failure
	}

	vaccel__torch__tensor__init(tensor);
	tensor->data.data = (uint8_t *)data;
	tensor->data.len = data_size;
	tensor->n_dims = n_dims;
	tensor->dims = dims;
	tensor->type = type;

	// Add the tensor to the array
	Vaccel__Torch__Tensor **new_tensors = realloc(*tensors, (*n_tensors + 1) * sizeof(Vaccel__Torch__Tensor *));
	if (!new_tensors) {
		free(tensor);
		return -1; // Memory allocation failure
	}

	new_tensors[*n_tensors] = tensor;
	*tensors = new_tensors;
	(*n_tensors)++;

	return 0; // Success
}

int delete_torch_tensors(Vaccel__Torch__Tensor ***tensors, size_t *n_tensors) {
	if (!tensors || !n_tensors || *n_tensors == 0) {
		return -1; // Invalid parameters
	}

	for (size_t i = 0; i < *n_tensors; i++) {
		free((*tensors)[i]);
	}
	free(*tensors);
	*tensors = NULL;
	*n_tensors = 0;

	return 0; // Success
}

static struct prof_region torch_model_run_client_stats = PROF_REGION_INIT("torch_model_run_client");
static struct prof_region torch_model_run_transport_plus_server_stats = PROF_REGION_INIT("torch_model_run_transport_plus_server");

int torch_model_run(int64_t session_id, int64_t model_id, void *run_options, size_t run_options_size,
					 Vaccel__Torch__Tensor **in_tensors, size_t n_in_tensors,
					 Vaccel__Torch__Tensor ***out_tensors, size_t n_out_tensors) {
	prof_region_start(&torch_model_run_client_stats);

	Vaccel__Torch__ModelRunRequest request = VACCEL__TORCH__MODEL_RUN_REQUEST__INIT;
	request.session_id = session_id;
	request.model_id = model_id;
	request.run_options.data = (uint8_t *)run_options;
	request.run_options.len = run_options_size;
	request.n_in_tensors = n_in_tensors;
	request.in_tensors = in_tensors;
	request.nr_out_tensors = n_out_tensors;

	size_t packed_request_size = vaccel__torch__model_run_request__get_packed_size(&request);
	uint8_t *packed_request = malloc(packed_request_size);
	if (!packed_request) {
		return -1; // Memory allocation failure
	}

	vaccel__torch__model_run_request__pack(&request, packed_request);

	struct response_data packed_response = {0};
	int result = twirp_request("TorchModelRun", &torch_model_run_transport_plus_server_stats, packed_request, packed_request_size, &packed_response);
	free(packed_request);

	if (result != 0) {
		free(packed_response.data);
		return result; // Error during the request
	}

	printf("Response size: %zu\n", packed_response.size);

	Vaccel__Torch__ModelRunResponse *response =
		vaccel__torch__model_run_response__unpack(NULL, packed_response.size, (uint8_t *)packed_response.data);
	
	if (!response) {
		free(packed_response.data);
		return -1; // Failed to unpack response
	}

	if (response->out_tensors) {
		if (n_out_tensors != response->n_out_tensors) {
			free(packed_response.data);
			return -1;
		}
		*out_tensors = malloc(response->n_out_tensors * sizeof(Vaccel__Torch__Tensor *));
		if (!*out_tensors) {
			free(packed_response.data);
			return -1; // Memory allocation failure
		}

		for (size_t i = 0; i < response->n_out_tensors; i++) {
			(*out_tensors)[i] = malloc(sizeof(Vaccel__Torch__Tensor));
			if (!(*out_tensors)[i]) {
				free(packed_response.data);
				return -1; // Memory allocation failure
			}
			vaccel__torch__tensor__init((*out_tensors)[i]);

			(*out_tensors)[i]->data.len = response->out_tensors[i]->data.len;
			(*out_tensors)[i]->data.data = malloc(response->out_tensors[i]->data.len);
			if (!(*out_tensors)[i]->data.data) {
				free(packed_response.data);
				return -1; // Memory allocation failure
			}
			memcpy((*out_tensors)[i]->data.data, response->out_tensors[i]->data.data, response->out_tensors[i]->data.len);
			
			(*out_tensors)[i]->n_dims = response->out_tensors[i]->n_dims;
			(*out_tensors)[i]->dims = malloc(response->out_tensors[i]->n_dims * sizeof(int64_t));
			if (!(*out_tensors)[i]->dims) {
				free(packed_response.data);
				return -1; // Memory allocation failure
			}
			for (size_t j = 0; j < response->out_tensors[i]->n_dims; j++) {
				(*out_tensors)[i]->dims[j] = response->out_tensors[i]->dims[j];
			}
			
			(*out_tensors)[i]->type = response->out_tensors[i]->type;
		}
	} else {
		*out_tensors = NULL;
	}
	vaccel__torch__model_run_response__free_unpacked(response, NULL);
	free(packed_response.data);

	prof_region_stop(&torch_model_run_client_stats);

	return result; // Success
}

// Cleanup function to be called when the library is unloaded
__attribute__((destructor, used))
static void cleanup_prof_region(void) {
	prof_region_print(&create_session_client_stats);
	prof_region_print(&create_session_transport_plus_server_stats);

	prof_region_print(&update_session_client_stats);
	prof_region_print(&update_session_transport_plus_server_stats);

	prof_region_print(&destroy_session_client_stats);
	prof_region_print(&destroy_session_transport_plus_server_stats);

	prof_region_print(&register_resource_client_stats);
	prof_region_print(&register_resource_transport_plus_server_stats);
	
	prof_region_print(&unregister_resource_client_stats);
	prof_region_print(&unregister_resource_transport_plus_server_stats);
	
	prof_region_print(&image_classification_client_stats);
	prof_region_print(&image_classification_client_pack_stats);
	prof_region_print(&image_classification_transport_plus_server_stats);

	prof_region_print(&genop_client_stats);
	prof_region_print(&genop_transport_plus_server_stats);

	prof_region_print(&tf_model_load_client_stats);
	prof_region_print(&tf_model_load_transport_plus_server_stats);
	
	prof_region_print(&tf_model_unload_client_stats);
	prof_region_print(&tf_model_unload_transport_plus_server_stats);

	prof_region_print(&tf_model_run_client_stats);
	prof_region_print(&tf_model_run_transport_plus_server_stats);

	prof_region_print(&tflite_model_load_client_stats);
	prof_region_print(&tflite_model_load_transport_plus_server_stats);

	prof_region_print(&tflite_model_unload_client_stats);
	prof_region_print(&tflite_model_unload_transport_plus_server_stats);

	prof_region_print(&tflite_model_run_client_stats);
	prof_region_print(&tflite_model_run_transport_plus_server_stats);

	prof_region_print(&torch_model_load_client_stats);
	prof_region_print(&torch_model_load_transport_plus_server_stats);

	prof_region_print(&torch_model_run_client_stats);
	prof_region_print(&torch_model_run_transport_plus_server_stats);

	// Release profiler regions
	prof_region_release(&create_session_client_stats);
	prof_region_release(&create_session_transport_plus_server_stats);
	
	prof_region_release(&update_session_client_stats);
	prof_region_release(&update_session_transport_plus_server_stats);
	
	prof_region_release(&destroy_session_client_stats);
	prof_region_release(&destroy_session_transport_plus_server_stats);
	
	prof_region_release(&register_resource_client_stats);
	prof_region_release(&register_resource_transport_plus_server_stats);
	
	prof_region_release(&unregister_resource_client_stats);
	prof_region_release(&unregister_resource_transport_plus_server_stats);
	
	prof_region_release(&image_classification_client_stats);
	prof_region_release(&image_classification_transport_plus_server_stats);
	
	prof_region_release(&genop_client_stats);
	prof_region_release(&genop_transport_plus_server_stats);
	
	prof_region_release(&tf_model_load_client_stats);
	prof_region_release(&tf_model_load_transport_plus_server_stats);
	
	prof_region_release(&tf_model_unload_client_stats);
	prof_region_release(&tf_model_unload_transport_plus_server_stats);
	
	prof_region_release(&tf_model_run_client_stats);
	prof_region_release(&tf_model_run_transport_plus_server_stats);
	
	prof_region_release(&tflite_model_load_client_stats);
	prof_region_release(&tflite_model_load_transport_plus_server_stats);
	
	prof_region_release(&tflite_model_unload_client_stats);
	prof_region_release(&tflite_model_unload_transport_plus_server_stats);
	
	prof_region_release(&tflite_model_run_client_stats);
	prof_region_release(&tflite_model_run_transport_plus_server_stats);
	
	prof_region_release(&torch_model_load_client_stats);
	prof_region_release(&torch_model_load_transport_plus_server_stats);
	
	prof_region_release(&torch_model_run_client_stats);
	prof_region_release(&torch_model_run_transport_plus_server_stats);

	slog_destroy();
}
