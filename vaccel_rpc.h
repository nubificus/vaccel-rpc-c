#ifndef VACCEL_RPC_H
#define VACCEL_RPC_H

#include <stdint.h>
#include "session.pb-c.h"
#include "resource.pb-c.h"
#include "image.pb-c.h"
#include "genop.pb-c.h"
#include "tf.pb-c.h"
#include "tflite.pb-c.h"
#include "torch.pb-c.h"
#include "empty.pb-c.h"
#include "vaccel.pb-c.h"

int create_session(uint32_t flags, int64_t *session_id);
int update_session(int64_t session_id, uint32_t flags);
int destroy_session(int64_t session_id);

int add_blob(Vaccel__Resource__Blob ***blobs, size_t *n_blobs,
			uint32_t type, const char *name, const uint8_t *data, uint32_t size);
int delete_blobs(Vaccel__Resource__Blob ***blobs, size_t *n_blobs);
int register_resource(char **paths, size_t n_paths, Vaccel__Resource__Blob **blobs, size_t n_blobs, uint32_t resource_type, int64_t *resource_id, int64_t session_id);
int unregister_resource(int64_t session_id, int64_t resource_id);

int image_classification(int64_t session_id, const uint8_t *image, size_t image_size, char **label_buf);

int add_arg(Vaccel__Genop__Arg ***args, size_t *n_args,
			uint32_t argtype, const uint8_t *buf, uint32_t size);
int delete_args(Vaccel__Genop__Arg ***args, size_t *n_args);
int genop(int64_t session_id, Vaccel__Genop__Arg **read_args, size_t n_read_args,
		  Vaccel__Genop__Arg **write_args, size_t n_write_args);

int tf_model_load(int64_t session_id, int64_t model_id, uint8_t *code, char **msg);
int tf_model_unload(int64_t session_id, int64_t model_id, uint8_t *code, char **msg);
int add_tf_node(Vaccel__Tf__Node ***nodes, size_t *n_nodes, const char *name, int id);
int delete_tf_nodes(Vaccel__Tf__Node ***nodes, size_t *n_nodes);
int add_tf_tensor(Vaccel__Tf__Tensor ***tensors, size_t *n_tensors,
				const uint8_t *data, size_t data_size, int64_t *dims, size_t n_dims, int type);
int delete_tf_tensors(Vaccel__Tf__Tensor ***tensors, size_t *n_tensors);
int tf_model_run(int64_t session_id, int64_t model_id, void *run_options, size_t run_options_size,
				Vaccel__Tf__Node **in_nodes, size_t n_in_nodes,
				Vaccel__Tf__Node **out_nodes, size_t n_out_nodes,
				Vaccel__Tf__Tensor **in_tensors, size_t n_in_tensors,
				Vaccel__Tf__Tensor ***out_tensors, size_t *n_out_tensors,
				uint8_t *code, char **msg);

int tflite_model_load(int64_t session_id, int64_t model_id);
int tflite_model_unload(int64_t session_id, int64_t model_id);
int add_tflite_tensor(Vaccel__Tflite__Tensor ***tensors, size_t *n_tensors,
					const uint8_t *data, size_t data_size, int32_t *dims, size_t n_dims, int type);
int delete_tflite_tensors(Vaccel__Tflite__Tensor ***tensors, size_t *n_tensors);
int tflite_model_run(int64_t session_id, int64_t model_id,
					Vaccel__Tflite__Tensor **in_tensors, size_t n_in_tensors,
					Vaccel__Tflite__Tensor ***out_tensors, size_t n_out_tensors,
					uint8_t *code, char **msg);

int torch_model_load(int64_t session_id, int64_t model_id);
int add_torch_tensor(Vaccel__Torch__Tensor ***tensors, size_t *n_tensors,
					const uint8_t *data, size_t data_size, int64_t *dims, size_t n_dims, int type);
int delete_torch_tensors(Vaccel__Torch__Tensor ***tensors, size_t *n_tensors);
int torch_model_run(int64_t session_id, int64_t model_id, void *run_options, size_t run_options_size,
					Vaccel__Torch__Tensor **in_tensors, size_t n_in_tensors,
					Vaccel__Torch__Tensor ***out_tensors, size_t n_out_tensors);
		
#endif // VACCEL_RPC_H
