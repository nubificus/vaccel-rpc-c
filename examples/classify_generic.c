#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include "twirp_client_util.h"
#include "vaccel_rpc.h"

#define STR_SIZE_MAX 512

int main(int argc, char *argv[]) {
	if (argc < 2 && argc > 4) {
		fprintf(stderr, "Usage: %s <image_file> [<model_path>] [iterations]\n", argv[0]);
		return 1;
	}

	const char *image_path = argv[1];
	const char *model_path = (argc >= 3) ? argv[2] : NULL;
	int iterations = (argc == 4) ? atoi(argv[3]) : 1;

	uint8_t *image_data = NULL;
	size_t image_size = 0;

	// Create a session
	int64_t session_id = -1;
	create_session(0, &session_id);
	if (session_id < 0) {
		fprintf(stderr, "Failed to create session\n");
		return 1;
	}

	printf("Initialized vAccel session %" PRId64 "\n", session_id);

	// Create model resource if model path is provided
	int64_t resource_id = -1;
	char **paths = NULL;
	int status = 0;
	if (model_path) {
		paths = malloc(1 * sizeof(char *));
		if (!paths) {
			fprintf(stderr, "Failed to allocate memory for paths\n");
			destroy_session(session_id);
			return 1;
		}

		paths[0] = strdup(model_path);
		if (!paths[0]) {
			fprintf(stderr, "Failed to allocate memory for model directory path\n");
			free(paths);
			destroy_session(session_id);
			return 1;
		}
		
		status = register_resource(paths, 1, NULL, 0, VACCEL__RESOURCE__RESOURCE_TYPE__MODEL, &resource_id, session_id);
		if (status) {
			fprintf(stderr, "Could not register model with session\n");
			goto release_session;
		}
	}

	// Load image file into memory
	FILE *f = fopen(image_path, "rb");
	if (!f) {
		perror("fopen");
		return 1;
	}

	fseek(f, 0, SEEK_END);
	image_size = ftell(f);
	rewind(f);

	image_data = malloc(image_size);
	if (!image_data) {
		fclose(f);
		fprintf(stderr, "Failed to allocate memory\n");
		return 1;
	}

	fread(image_data, 1, image_size, f);
	fclose(f);

	// Allocate buffer for label output and classify the image
	char *label_buf = calloc(STR_SIZE_MAX, sizeof(char));
	if (!label_buf) {
		fprintf(stderr, "Failed to allocate memory for label buffer\n");
		label_buf = NULL;
		status = 1;
		goto unregister_resource;
	}

	char *out_image_name = calloc(STR_SIZE_MAX, sizeof(char));
	if (!out_image_name) {
		fprintf(stderr, "Failed to allocate memory for output image name\n");
		out_image_name = NULL;
		status = 1;
		goto unregister_resource;
	}

	uint32_t op = 3; // Operation code for image classification
	Vaccel__Genop__Arg **read_args = NULL;
	size_t n_read_args = 0;
	Vaccel__Genop__Arg **write_args = NULL;
	size_t n_write_args = 0;
	
	add_arg(&read_args, &n_read_args, 0, (uint8_t *) &op, sizeof(op));
	add_arg(&read_args, &n_read_args, 0, image_data, image_size);
	add_arg(&write_args, &n_write_args, 0, label_buf, STR_SIZE_MAX);
	add_arg(&write_args, &n_write_args, 0, out_image_name, STR_SIZE_MAX); // Placeholder for output image name
	
	for (int i = 0; i < iterations; i++) {
		printf("Classifying image with generic operation: %s\n", image_path);
		status = genop(session_id, read_args, n_read_args, write_args, n_write_args);
		strcpy(label_buf, write_args[0]->buf.data); // Copy the label from the output argument

		if (status != 0) {
			fprintf(stderr, "Could not run image classify op: %d\n", status);
		} else {
			printf("Classification tags: %s\n", label_buf);
			printf("Classification image name: %s\n", out_image_name);
		}
	}

	// Cleanup
	unregister_resource:
		if (model_path)	{
			if (unregister_resource(session_id, resource_id)) {
				fprintf(stderr, "Failed to unregister resource\n");
			}
			free(paths[0]);
			free(paths);
		}
	release_session:
		if (destroy_session(session_id)) {
			fprintf(stderr, "Failed to destroy session\n");
		}
	
	free(image_data);
	free(label_buf);
	free(out_image_name);
	delete_args(&read_args, &n_read_args);
	delete_args(&write_args, &n_write_args);

	return status;
}
