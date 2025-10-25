project('slog', 'c',
  version: '1.8',
  default_options: ['c_std=c99'],
  license: 'MIT'
)

# Add thread dependency for pthread
thread_dep = dependency('threads')

# Slog source files
slog_sources = files(
  'src/slog.c',
)

# Slog include directory
slog_inc = include_directories('src')

# Build slog as a static library
slog_lib = static_library('slog',
  slog_sources,
  include_directories: slog_inc,
  dependencies: thread_dep,
  install: true
)

# Install header
install_headers('src/slog.h')

# Create dependency object
slog_dep = declare_dependency(
  link_with: slog_lib,
  include_directories: slog_inc,
  dependencies: thread_dep
)

# Generate pkg-config file
pkg = import('pkgconfig')
pkg.generate(
  slog_lib,
  name: 'slog',
  description: 'Advanced cross-platform logging library for C/C++',
  version: meson.project_version(),
)
