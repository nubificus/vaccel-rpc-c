#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "twirp_client_util.h"
#include "vaccel_rpc.h"
#include "inference_helpers.h"

int main(int argc, char *argv[]) {
	if (argc < 4 || argc > 5) {
		fprintf(stderr,
			"Usage: %s <image_file> <model_dir> <labels_file> [iterations]\n",
			argv[0]);
		return VACCEL_EINVAL;
	}

	const char *image_file = argv[1];
	const char *model_dir = argv[2];
	const char *labels_file = argv[3];
	int iterations = (argc == 5) ? atoi(argv[4]) : 1;

	float *image_data = NULL;
	size_t image_size = 0;

	// Create a session
	int64_t session_id = -1;
	create_session(0, &session_id);
	if (session_id < 0) {
		fprintf(stderr, "Could not initialize vAccel session\n");
		return 1;
	}

	printf("Initialized vAccel session %" PRId64 "\n", session_id);

	// Create model resource
	int64_t resource_id = -1;

	char **paths = malloc(1 * sizeof(char *));
	if (!paths) {
		fprintf(stderr, "Failed to allocate memory for paths\n");
		destroy_session(session_id);
		return 1;
	}

	paths[0] = strdup(model_dir);
	if (!paths[0]) {
		fprintf(stderr, "Failed to allocate memory for model directory path\n");
		free(paths);
		destroy_session(session_id);
		return 1;
	}

	int status = register_resource(paths, 1, NULL, 0, VACCEL__RESOURCE__RESOURCE_TYPE__MODEL, &resource_id, session_id);
	if (status) {
		fprintf(stderr, "Could not register model with session\n");
		goto release_session;
	}

	// Load TensorFlow model
	status = tflite_model_load(session_id, resource_id);
	if (status != 0) {
		fprintf(stderr, "Could not load graph from model\n");
		goto unregister_resource;
	}

	// Prepare input tensors
	Vaccel__Tflite__Tensor **in_tensors = NULL;
	size_t n_in_tensors = 0;
	int32_t dims[] = { 1, INFERENCE_IMAGE_HEIGHT, INFERENCE_IMAGE_WIDTH, INFERENCE_IMAGE_CHANNELS };
	status = inference_load_and_preprocess_image((char *)image_file,
							INFERENCE_IMAGE_FORMAT_TF,
							&image_data, &image_size);

	status = add_tflite_tensor(&in_tensors, &n_in_tensors, (uint8_t *)image_data, image_size, dims, 4, VACCEL__TFLITE__DATA_TYPE__FLOAT32);
	if (status) {
		fprintf(stderr, "Could not add input tensor\n");
		goto delete_tflite_model;
	}

	Vaccel__Tflite__Tensor **out_tensors = NULL;
	size_t n_out_tensors = 1;

	for (int i = 0; i < iterations; i++) {
		uint8_t code;
		char *msg;
		status = tflite_model_run(session_id, resource_id,
							in_tensors, n_in_tensors,
							&out_tensors, n_out_tensors,
							&code, &msg);
		if (status) {
			fprintf(stderr, "Could not run tflite op: %d\n", status);
			goto delete_in_tensors;
		}
		
		printf("Session run status => code: %" PRIu8 " message: %s\n", code, msg);
		free(msg);

		// Process output tensors
		printf("Success!\n");
		
		for (size_t j = 0; j < n_out_tensors; j++) {
			printf("Output tensor %zu => type:%d nr_dims:%zu size:%zuB\n",
				j,
				out_tensors[j]->type,
				out_tensors[j]->n_dims,
				out_tensors[j]->data.len);

			status = inference_process_result((float *)out_tensors[j]->data.data, labels_file);
			if (status) {
				fprintf(stderr, "Could not process results\n");
			}

			free(out_tensors[j]->data.data);
			free(out_tensors[j]->dims);
			free(out_tensors[j]);
		}
		free(out_tensors);
	}

	delete_in_tensors:
		if (delete_tflite_tensors(&in_tensors, &n_in_tensors)) {
			fprintf(stderr, "Failed to delete input tensors\n");
		}
	delete_tflite_model:
		if (tflite_model_unload(session_id, resource_id)) {
			fprintf(stderr, "Failed to unload TensorFlow Lite model\n");
		}

	unregister_resource:
		if (unregister_resource(session_id, resource_id)) {
			fprintf(stderr, "Failed to unregister resource\n");
		}
	release_session:
		if (destroy_session(session_id)) {
			fprintf(stderr, "Failed to destroy session\n");
		}


	free(image_data);
	free(paths[0]);
	free(paths);
	return status;
}
