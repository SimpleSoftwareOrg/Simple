#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "lib/rt/evcat/evcat.h"

static void t_framecheck_sizes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(framecheck_wanted), 88u);
    CHECK_EQ_U64(test, sizeof(framecheck_done), 48u);
    CHECK_EQ_U64(test, FRAMECHECK_WANTED_BYTES, 88u);
    CHECK_EQ_U64(test, FRAMECHECK_DONE_BYTES, 48u);
    CHECK_EQ_U64(test, FRAMECHECK_HASH_BYTES, 32u);
    CHECK_EQ_U64(test, FRAMECHECK_TOL_MAX, 100u);
    CHECK_EQ_U64(test, offsetof(framecheck_wanted, frame_hash), 8u);
    CHECK_EQ_U64(test, offsetof(framecheck_wanted, ref_hash), 40u);
    CHECK_EQ_U64(test, offsetof(framecheck_wanted, left), 72u);
    CHECK_EQ_U64(test, offsetof(framecheck_wanted, top), 74u);
    CHECK_EQ_U64(test, offsetof(framecheck_wanted, width), 76u);
    CHECK_EQ_U64(test, offsetof(framecheck_wanted, height), 78u);
}

static void t_framecheck_fields_and_codes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(framecheck_wanted, kind), 80u);
    CHECK_EQ_U64(test, offsetof(framecheck_wanted, tol_pct), 81u);
    CHECK_EQ_U64(test, offsetof(framecheck_wanted, delta), 82u);
    CHECK_EQ_U64(test, offsetof(framecheck_wanted, reserved), 83u);
    CHECK_EQ_U64(test, offsetof(framecheck_done, outcome), 8u);
    CHECK_EQ_U64(test, offsetof(framecheck_done, reserved), 9u);
    CHECK_EQ_U64(test, offsetof(framecheck_done, differing), 12u);
    CHECK_EQ_U64(test, offsetof(framecheck_done, digest), 16u);
    CHECK_EQ_U64(test, FRAMECHECK_KIND_HASH, 1u);
    CHECK_EQ_U64(test, FRAMECHECK_KIND_CROP, 2u);
    CHECK_EQ_U64(test, FRAMECHECK_MATCH, 1u);
    CHECK_EQ_U64(test, FRAMECHECK_NO_MATCH, 2u);
    CHECK_EQ_U64(test, FRAMECHECK_FRAME_MISSING, 3u);
    CHECK_EQ_U64(test, FRAMECHECK_REF_MISSING, 4u);
    CHECK_EQ_U64(test, FRAMECHECK_FRAME_BAD, 5u);
}

static void t_framecheck_outcomes_and_entries_pinned(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_U64(test, FRAMECHECK_REF_BAD, 6u);
    CHECK_EQ_U64(test, FRAMECHECK_REQUEST_BAD, 7u);
    for (uint16_t index = 0u; index < framecheck_library.entry_count; index++) {
        const ev_entry *entry = framecheck_library.entries[index];
        CHECK_EQ_I64(test, evcat_entry_check(entry, &report), EVCAT_OK);
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        CHECK_EQ_I64(test, entry->tail, EV_TAIL_NONE);
    }
}

CTEST_SUITE("framecheck_rows",
            {"framecheck_sizes_pinned", t_framecheck_sizes_pinned},
            {"framecheck_fields_and_codes_pinned", t_framecheck_fields_and_codes_pinned},
            {"framecheck_outcomes_and_entries_pinned", t_framecheck_outcomes_and_entries_pinned})
