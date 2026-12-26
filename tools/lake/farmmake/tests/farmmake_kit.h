#ifndef TOOLS_LAKE_FARMMAKE_TESTS_FARMMAKE_KIT_H
#define TOOLS_LAKE_FARMMAKE_TESTS_FARMMAKE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "tools/lake/farmmake/farmmake.h"
#include "tools/lake/placereplay/placereplay_read.h"

typedef struct farmmake_kit_files {
    placereplay_machines machines;
    placereplay_classes classes;
    placereplay_jobs jobs;
} farmmake_kit_files;

farmmake_request farmmake_kit_machines(uint64_t seed, uint32_t machines);
farmmake_request farmmake_kit_classes(uint64_t seed, uint32_t classes);
farmmake_request farmmake_kit_day(uint64_t seed, uint32_t jobs, uint32_t classes, uint32_t left_out);
core_str_t farmmake_kit_text(uint32_t slot, const farmmake_request *request);
const farmmake_kit_files *farmmake_kit_read(uint32_t slot, const farmmake_request *day, uint32_t machines);
const char *farmmake_kit_digest(core_str_t text);
void farmmake_kit_soil(void);
void farmmake_kit_require(bool holds);

#endif
