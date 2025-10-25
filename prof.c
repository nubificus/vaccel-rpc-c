// SPDX-License-Identifier: Apache-2.0

#include "prof.h"
#include <bits/time.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define NS_PER_SEC 1000000000L

enum { MIN_SAMPLES = 1024, MAX_NAME = 256 };

static uint64_t get_tstamp_nsec(void)
{
	struct timespec tp;

	clock_gettime(CLOCK_MONOTONIC_RAW, &tp);

	return (uint64_t)tp.tv_sec * NS_PER_SEC + (uint64_t)tp.tv_nsec;
}

bool prof_enabled(void)
{
	static bool enabled = false;
	static bool initialized = false;

	if (!initialized) {
		const char *env = getenv("VACCEL_PROFILING_ENABLED");
		enabled = env && strcmp(env, "1") == 0;
		initialized = true;
	}

	return enabled;
}

static void prof_sample_start(struct prof_sample *sample)
{
	sample->start = get_tstamp_nsec();
	sample->time = 0;
}

static void prof_sample_stop(struct prof_sample *sample)
{
	sample->time = get_tstamp_nsec() - sample->start;
}

static int grow_samples_array(struct prof_region *region)
{
	size_t alloc_size = (region->size) ? region->size * 2 : MIN_SAMPLES;

	struct prof_sample *new_ptr =
		realloc(region->samples, alloc_size * sizeof(*new_ptr));
	if (!new_ptr)
		return VACCEL_ENOMEM;

	region->samples = new_ptr;
	region->size = alloc_size;

	return VACCEL_OK;
}

/* This will return that last used sample entry or NULL if no entries
 * have been used */
static struct prof_sample *get_last_sample(const struct prof_region *region)
{
	size_t size = region->nr_entries;

	if (!size)
		return NULL;

	return &region->samples[size - 1];
}

/* Get next available profiling sample entry
 *
 * This will return the first unused sample entry. If needed it will
 * grow the capacity of the array */
static struct prof_sample *get_next_sample(struct prof_region *region)
{
	size_t pos = region->nr_entries;

	/* The array is full. Try to grow it */
	if (pos >= region->size)
		if (grow_samples_array(region) != VACCEL_OK)
			return NULL;

	region->nr_entries++;
	return &region->samples[pos];
}

int prof_region_start(struct prof_region *region)
{
	if (!prof_enabled())
		return VACCEL_OK;

	if (!region) {
		error("[client_prof] start region: Invalid profiling region");
		return VACCEL_EINVAL;
	}

	debug("Start profiling region %s", region->name);

	struct prof_sample *sample = get_next_sample(region);
	if (!sample)
		return VACCEL_ENOMEM;

	prof_sample_start(sample);

	return VACCEL_OK;
}

int prof_region_stop(const struct prof_region *region)
{
	if (!prof_enabled())
		return VACCEL_OK;

	if (!region) {
		error("[client_prof] stop region: Invalid profiling region");
		return VACCEL_EINVAL;
	}

	debug("Stop profiling region %s", region->name);

	struct prof_sample *sample = get_last_sample(region);
	if (!sample)
		return VACCEL_ENOENT;

	prof_sample_stop(sample);

	return VACCEL_OK;
}

int prof_region_init(struct prof_region *region, const char *name)
{
	if (!prof_enabled())
		return VACCEL_OK;

	if (!region) {
		error("[client_prof] init region: Invalid profiling region");
		return VACCEL_EINVAL;
	}

	if (name == NULL) {
		region->name = malloc(MAX_NAME);
		if (!region->name)
			return VACCEL_ENOMEM;
		memset((void *)region->name, 0, MAX_NAME);
	} else if (name) {
		region->name = strdup(name);
		if (!region->name)
			return VACCEL_ENOMEM;
	} else {
		error("[client_prof] init region: Invalid region name");
		return VACCEL_EINVAL;
	}

	region->name_owned = true;

	region->nr_entries = 0;
	if (grow_samples_array(region) != VACCEL_OK)
		goto free_name;

	return VACCEL_OK;

free_name:
	free((void *)region->name);
	return VACCEL_ENOMEM;
}

int prof_region_release(struct prof_region *region)
{
	if (!prof_enabled())
		return VACCEL_OK;

	if (!region) {
		error("[client_prof] release region: Invalid profiling region");
		return VACCEL_EINVAL;
	}

	if (region->samples)
		free(region->samples);

	if (region->name && region->name_owned)
		free((void *)region->name);

	region->name = NULL;
	region->name_owned = false;
	region->nr_entries = 0;
	region->samples = NULL;
	region->size = 0;

	return VACCEL_OK;
}

int prof_region_print(const struct prof_region *region)
{
	if (!prof_enabled())
		return VACCEL_OK;

	if (!region) {
		error("[client_prof] print region: Invalid profiling region");
		return VACCEL_EINVAL;
	}

	if (!region->nr_entries)
		return VACCEL_OK;

	uint64_t total_time = 0;
	for (size_t i = 0; i < region->nr_entries; ++i)
		total_time += region->samples[i].time;

	info("[client_prof] %s: total_time: %lu nsec nr_entries: %lu",
		    region->name, total_time, region->nr_entries);

	return VACCEL_OK;
}

/* Run automatically before main() */
__attribute__((constructor))
static void setup_slog(void) {
	/* Init slog: all levels, not thread-safe */
	slog_init(NULL, SLOG_FLAGS_ALL, 0);

	/* Configure logging to screen with flush */
	slog_config_t cfg;
	slog_config_get(&cfg);
	cfg.nToScreen = 1;      /* enable stdout */
	cfg.nFlush    = 1;      /* flush immediately */
	cfg.nFlags    = SLOG_FLAGS_ALL;  /* allow all levels */
	slog_config_set(&cfg);

	/* Enable INFO explicitly */
	slog_enable(SLOG_INFO);

	/* Enable profiling by default */
	setenv("VACCEL_PROFILING_ENABLED", "1", 0);
}