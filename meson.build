project('vaccel-c', 'c',
  version: '0.1.0',
  default_options: [
    'c_std=c11',
    'buildtype=debug',
  ],
  meson_version: '>=0.63.0'
)

# Add common compile arguments for POSIX features
add_project_arguments('-D_POSIX_C_SOURCE=200809L', language: 'c')

# Dependencies
protobuf_c_dep = dependency('libprotobuf-c')
curl_dep = dependency('libcurl')
microhttpd_dep = dependency('libmicrohttpd')
math_dep = meson.get_compiler('c').find_library('m', required: false)

# Slog from subproject
slog_proj = subproject('slog')
slog_dep = slog_proj.get_variable('slog_dep')

# VAccel dependency
vaccel_dep = dependency('vaccel', required: true)

# Protobuf code generation
protoc_c = find_program('protoc-c', 'protoc')
proto_dir = meson.current_source_dir() / 'rpc'

# Find all proto files except service.proto
proto_files_raw = run_command('find', proto_dir, '-name', '*.proto',
  '-not', '-name', 'service.proto', check: true).stdout().strip().split('\n')

# Filter and convert to files() objects
proto_files = []
foreach p : proto_files_raw
  if p != ''
    proto_files += files(p)
  endif
endforeach

# Generate protobuf-c code
protoc_gen = generator(protoc_c,
  output: ['@BASENAME@.pb-c.c', '@BASENAME@.pb-c.h'],
  arguments: [
    '--proto_path=' + proto_dir,
    '--c_out=@BUILD_DIR@',
    '@INPUT@'
  ]
)

gen_sources = protoc_gen.process(proto_files)

# Common sources
common_src = files(
  'twirp_client_util.c',
  'vaccel_rpc.c',
  'prof.c',
)

common_src += gen_sources

# Common includes
common_inc = include_directories('.')

# Common dependencies (including vaccel for clients)
common_deps = [
  protobuf_c_dep,
  curl_dep,
  slog_dep,
  vaccel_dep,
]

# Server executable
vaccel_c_server = executable('vaccel-c-server',
  sources: [
    'server.c',
    'handlers.c',
    gen_sources,
  ],
  include_directories: common_inc,
  dependencies: [
    protobuf_c_dep,
    microhttpd_dep,
    vaccel_dep,
    slog_dep,
  ],
  install: true
)

# Client Examples

## Image Classification client
vaccel_classify = executable('vaccel_classify',
  sources: [
    'examples/classify.c',
    common_src,
  ],
  include_directories: common_inc,
  dependencies: common_deps,
  install: true
)

## Image Classification with Generic Operation client
vaccel_classify_generic = executable('vaccel_classify_generic',
  sources: [
    'examples/classify_generic.c',
    common_src,
  ],
  include_directories: common_inc,
  dependencies: common_deps,
  install: true
)

# Common inference helpers
inference_helpers = files('examples/common/inference_helpers.c')
inference_inc = include_directories('examples/common')

## TensorFlow Inference client
vaccel_tf_inference = executable('vaccel_tf_inference',
  sources: [
    'examples/tf_inference.c',
    inference_helpers,
    common_src,
  ],
  include_directories: [common_inc, inference_inc],
  dependencies: common_deps + [math_dep],
  install: true
)

## TensorFlow Lite Inference client
vaccel_tflite_inference = executable('vaccel_tflite_inference',
  sources: [
    'examples/tflite_inference.c',
    inference_helpers,
    common_src,
  ],
  include_directories: [common_inc, inference_inc],
  dependencies: common_deps + [math_dep],
  install: true
)

## PyTorch Inference client
vaccel_torch_inference = executable('vaccel_torch_inference',
  sources: [
    'examples/torch_inference.c',
    inference_helpers,
    common_src,
  ],
  include_directories: [common_inc, inference_inc],
  dependencies: common_deps + [math_dep],
  install: true
)

# Export dependencies for parent projects
vaccel_rpc_client_dep = declare_dependency(
  sources: common_src,
  include_directories: common_inc,
  dependencies: common_deps,
)

# Export the server as well (for the rpc-agent option)
vaccel_rpc_agent = vaccel_c_server

# Make available for parent project
meson.override_dependency('vaccel-rpc-client', vaccel_rpc_client_dep)
