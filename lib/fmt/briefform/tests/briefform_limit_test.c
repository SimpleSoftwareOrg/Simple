#include "ctest/ctest.h"
#include "lib/fmt/briefform/tests/briefform_kit.h"

#define LEFT_OUT "\nLeft out: with it this text would have more than 65,536 bytes.\n"

enum { MAP_FITS = 63606, TASK_FITS = 63516, LONG_PART = 40000 };

static briefform_parts parts;
static char room[BRIEFFORM_ROOM];

static void gives(ctest_t *test, size_t bytes, uint32_t left_out, uint32_t parts_out) {
    briefform_brief brief = briefform_write(&parts, room);
    CHECK_EQ_U64(test, brief.reason, BRIEFFORM_OK);
    CHECK_EQ_U64(test, brief.text.len, bytes);
    CHECK_EQ_U64(test, brief.left_out, left_out);
    CHECK_EQ_U64(test, briefform_kit_count(brief.text, LEFT_OUT), parts_out);
}

static void start(size_t map, size_t decisions, size_t patch) {
    briefform_kit_sample(&parts, CREWROLE_CODER);
    if (map > 0) parts.map = briefform_kit_long(map);
    if (decisions > 0) parts.decisions = briefform_kit_long(decisions);
    if (patch > 0) parts.patch = briefform_kit_long(patch);
}

static void t_the_map_goes_first_and_the_task_never(ctest_t *test) {
    start(MAP_FITS, 0, 0);
    gives(test, BRIEFFORM_BYTES, 0, 0);
    start(MAP_FITS + 1, 0, 0);
    gives(test, 1992, BRIEFFORM_MAP, 1);
    start(LONG_PART, LONG_PART, 0);
    gives(test, 41963, BRIEFFORM_MAP, 1);
    start(LONG_PART, LONG_PART, LONG_PART);
    gives(test, 42006, BRIEFFORM_MAP | BRIEFFORM_DECISIONS, 2);
    start(0, 0, BRIEFFORM_KIT_LONG);
    gives(test, 2068, BRIEFFORM_MAP | BRIEFFORM_DECISIONS | BRIEFFORM_PATCH, 3);
}

static void t_an_empty_part_is_not_named(ctest_t *test) {
    start(0, BRIEFFORM_KIT_LONG, 0);
    parts.map = briefform_kit_own("");
    gives(test, 1937, BRIEFFORM_DECISIONS, 1);
    CHECK_EQ_U64(test, briefform_kit_count(briefform_write(&parts, room).text, "# Map of the repository"), 0);
}

static void t_a_task_that_does_not_fit_is_refused(ctest_t *test) {
    start(BRIEFFORM_BYTES, BRIEFFORM_BYTES, BRIEFFORM_BYTES);
    parts.task = briefform_kit_long(TASK_FITS);
    gives(test, BRIEFFORM_BYTES, BRIEFFORM_MAP | BRIEFFORM_DECISIONS | BRIEFFORM_PATCH, 3);
    parts.task = briefform_kit_long(TASK_FITS + 1);
    briefform_brief brief = briefform_write(&parts, room);
    CHECK_EQ_U64(test, brief.reason, BRIEFFORM_TOO_LONG);
    CHECK(test, brief.text.len == 0 && brief.same_bytes == 0 && brief.left_out == 0);
}

CTEST_SUITE("briefform_limit",
            {"the_map_goes_first_and_the_task_never", t_the_map_goes_first_and_the_task_never},
            {"an_empty_part_is_not_named", t_an_empty_part_is_not_named},
            {"a_task_that_does_not_fit_is_refused", t_a_task_that_does_not_fit_is_refused})
