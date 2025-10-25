#ifndef PROF_H
#define PROF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <slog.h>

#ifndef VACCEL_OK
#define VACCEL_OK 0
#define VACCEL_ENOENT 2   /* ENOENT */
#define VACCEL_EINVAL 22   /* EINVAL */
#define VACCEL_ENOMEM 12   /* ENOMEM */
#define VACCEL_EIO 5   /* EIO    */
#endif

#define info slog_info
#define debug slog_debug
#define error slog_error

struct prof_sample {
	/* Timestamp (nsec) of entering the region */
	uint64_t start;

	/* Time (nsec) elapsed inside the region */
	uint64_t time;
};

struct prof_region {
	/* Name of the region */
	const char *name;

	/* 'true' if we own the memory of 'name' */
	bool name_owned;

	/* Number of collected samples */
	size_t nr_entries;

	/* Array of collected samples */
	struct prof_sample *samples;

	/* Allocated size for the array */
	size_t size;
};

#define PROF_REGION_INIT(name) { (name), false, 0, NULL, 0 }

bool prof_enabled(void);

/* Start profiling a region */
int prof_region_start(struct prof_region *region);

/* Stop profiling a region */
int prof_region_stop(const struct prof_region *region);

/* Print profiling results of a region */
int prof_region_print(const struct prof_region *region);

/* Initialize a profiling region */
int prof_region_init(struct prof_region *region,
			    const char *name);

/* Destroy a profiling region */
int prof_region_release(struct prof_region *region);

#endif /* PROF_H */