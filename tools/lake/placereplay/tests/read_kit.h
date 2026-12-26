#ifndef TOOLS_LAKE_PLACEREPLAY_TESTS_READ_KIT_H
#define TOOLS_LAKE_PLACEREPLAY_TESTS_READ_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/lake/placereplay/placereplay_read.h"

typedef enum { KIT_MACHINES = 0, KIT_CLASSES, KIT_JOBS } kit_file;

const char *kit_head(kit_file file);
uint32_t kit_machines(const char *first, const char *second, placereplay_machines *machines);
uint32_t kit_classes(const char *first, const char *second, placereplay_classes *classes);
uint32_t kit_jobs(const char *first, const char *second, placereplay_jobs *jobs);
uint32_t kit_jobs_of(core_str_t text, placereplay_jobs *jobs);
core_str_t kit_fuzz_text(kit_file file, const uint8_t *data, size_t size);
void kit_require(bool holds);

#endif
