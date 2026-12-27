#ifndef LIB_RT_RAWFILE_TESTS_RAWFILE_COPYBOOK_H
#define LIB_RT_RAWFILE_TESTS_RAWFILE_COPYBOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"
#include "lib/rt/rawfile/tests/rawfile_walk_model.h"

enum { COPYBOOK_GROUPS = 128, COPYBOOK_MIXED = 9, COPYBOOK_SMALL_BYTES = FIXTURE_EVENT_BYTES + RAWFILE_COMMIT_BYTES };

typedef struct copybook_source {
    walk_model_image image;
    rawfile_place places[COPYBOOK_GROUPS];
    uint32_t ends[COPYBOOK_GROUPS + 1];
    uint32_t count;
} copybook_source;

bool copybook_places(copybook_source *source);
bool copybook_mixed(copybook_source *source);
bool copybook_small(copybook_source *source, uint32_t groups);
uint32_t copybook_end(const copybook_source *source, uint32_t groups);

bool copybook_put(const copybook_source *source, uint32_t bytes);
bool copybook_file_is(const copybook_source *source, uint32_t bytes);
rawfile_rc copybook_open(rawfile *file, rawfile_guard *guard, rawfile_opened *opened);
bool copybook_begin(const copybook_source *source, rawfile *file, rawfile_guard *guard);
rawfile_rc copybook_take(rawfile *file, const copybook_source *source, uint32_t from, uint32_t until);
rawfile_rc copybook_take_bytes(rawfile *file, const unsigned char *bytes, uint32_t count);
rawfile_rc copybook_aside(rawfile *file, uint64_t offset, uint64_t *records);
core_str_t copybook_side_name(void);
core_str_t copybook_mark_name(void);

#endif
