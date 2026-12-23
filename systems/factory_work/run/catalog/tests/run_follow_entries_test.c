#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

static unsigned char follow_room[RUN_FOLLOWS_BYTES + RUN_NOTE_MAX + 8u];

static evcat_validity follow_layout_and_values(const ev_entry *entry, uint32_t len) {
    evcat_validity layout = evcat_layout(entry, follow_room, len);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, follow_room, len);
}

static uint32_t pack_again_asked(const run_again_asked *record, uint32_t tail_bytes) {
    (void)memcpy(follow_room, record, RUN_AGAIN_ASKED_BYTES);
    (void)memset(follow_room + RUN_AGAIN_ASKED_BYTES, 'a', tail_bytes);
    return RUN_AGAIN_ASKED_BYTES + tail_bytes;
}

static uint32_t pack_follows(const run_follows *record, uint32_t tail_bytes) {
    (void)memcpy(follow_room, record, RUN_FOLLOWS_BYTES);
    (void)memset(follow_room + RUN_FOLLOWS_BYTES, 'b', tail_bytes);
    return RUN_FOLLOWS_BYTES + tail_bytes;
}

static uint32_t pack_clone_check(const run_clone_check *record) {
    (void)memcpy(follow_room, record, RUN_CLONE_CHECK_BYTES);
    return RUN_CLONE_CHECK_BYTES;
}

static void t_the_follow_entries_keep_their_kinds(ctest_t *test) {
    const uint32_t base = RUN_SCOPE * EV_SCOPE_KINDS;
    CHECK_EQ_U64(test, factory_run_catalog.entry_count, 77u);
    CHECK_EQ_U64(test, RUN_AGAIN_ASKED, 12361u);
    CHECK_EQ_U64(test, RUN_FOLLOWS, 12362u);
    CHECK_EQ_U64(test, RUN_CLONE_CHECK, 12363u);
    CHECK(test, factory_run_catalog.entries[RUN_AGAIN_ASKED - base] == &run_again_asked_entry);
    CHECK(test, factory_run_catalog.entries[RUN_FOLLOWS - base] == &run_follows_entry);
    CHECK(test, factory_run_catalog.entries[RUN_CLONE_CHECK - base] == &run_clone_check_entry);
}

static void t_the_follow_entries_keep_their_shapes(ctest_t *test) {
    CHECK(test, run_again_asked_entry.border == EV_EXTERNAL);
    CHECK(test, run_again_asked_entry.use == EV_CONSUMED);
    CHECK(test, run_follows_entry.border == EV_INTERNAL);
    CHECK(test, run_follows_entry.use == EV_CONSUMED);
    CHECK(test, run_clone_check_entry.border == EV_INTERNAL);
    CHECK(test, run_clone_check_entry.use == EV_CONSUMED);
    CHECK_EQ_U64(test, run_again_asked_entry.fixed_bytes, 56u);
    CHECK_EQ_U64(test, run_again_asked_entry.tail_max_bytes, 2048u);
    CHECK(test, run_again_asked_entry.tail == EV_TAIL_TEXT);
    CHECK_EQ_U64(test, run_follows_entry.fixed_bytes, 96u);
    CHECK_EQ_U64(test, run_follows_entry.tail_max_bytes, 2048u);
    CHECK(test, run_follows_entry.tail == EV_TAIL_TEXT);
    CHECK_EQ_U64(test, run_clone_check_entry.fixed_bytes, 48u);
    CHECK_EQ_U64(test, run_clone_check_entry.tail_max_bytes, 0u);
    CHECK(test, run_clone_check_entry.tail == EV_TAIL_NONE);
}

static void t_again_asked_note_and_source_hold(ctest_t *test) {
    run_again_asked record = {.call_seq = 1u, .run_id = 7u, .note_bytes = 1u, .source = RUN_SOURCE_SCREEN};
    uint32_t len = pack_again_asked(&record, 1u);
    CHECK_EQ_I64(test, follow_layout_and_values(&run_again_asked_entry, len), EVCAT_VALID);
    record.note_bytes = RUN_NOTE_MAX;
    record.source = RUN_SOURCE_TOOL;
    len = pack_again_asked(&record, RUN_NOTE_MAX);
    CHECK_EQ_I64(test, follow_layout_and_values(&run_again_asked_entry, len), EVCAT_VALID);
    record.note_bytes = 0u;
    len = pack_again_asked(&record, 0u);
    CHECK_EQ_I64(test, follow_layout_and_values(&run_again_asked_entry, len), EVCAT_OUT_OF_RANGE);
    record.note_bytes = RUN_NOTE_MAX + 1u;
    len = pack_again_asked(&record, RUN_NOTE_MAX + 1u);
    CHECK_EQ_I64(test, evcat_layout(&run_again_asked_entry, follow_room, len), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_values(&run_again_asked_entry, follow_room, len), EVCAT_OUT_OF_RANGE);
    record.note_bytes = 4u;
    len = pack_again_asked(&record, 3u);
    CHECK_EQ_I64(test, follow_layout_and_values(&run_again_asked_entry, len), EVCAT_TAIL_MISMATCH);
    record.source = 0u;
    len = pack_again_asked(&record, 4u);
    CHECK_EQ_I64(test, follow_layout_and_values(&run_again_asked_entry, len), EVCAT_OUT_OF_RANGE);
    record.source = RUN_SOURCE_TOOL + 1u;
    len = pack_again_asked(&record, 4u);
    CHECK_EQ_I64(test, follow_layout_and_values(&run_again_asked_entry, len), EVCAT_OUT_OF_RANGE);
}

static void t_again_asked_reserved_holds(ctest_t *test) {
    run_again_asked record = {.call_seq = 1u, .run_id = 7u, .note_bytes = 4u, .source = RUN_SOURCE_SCREEN};
    for (uint32_t idx = 0; idx < RUN_AGAIN_ASKED_RESERVED; idx++) {
        (void)memset(record.reserved, 0, RUN_AGAIN_ASKED_RESERVED);
        record.reserved[idx] = 1u;
        CHECK_EQ_I64(test, follow_layout_and_values(&run_again_asked_entry, pack_again_asked(&record, 4u)),
                     EVCAT_NOT_ZERO);
    }
}

static void t_follows_note_and_tries_hold(ctest_t *test) {
    run_follows record = {.run_id = 9u, .parent = 7u, .patch_bytes = 12u, .note_bytes = 1u, .tries = 1u};
    uint32_t len = pack_follows(&record, 1u);
    CHECK_EQ_I64(test, follow_layout_and_values(&run_follows_entry, len), EVCAT_VALID);
    record.note_bytes = RUN_NOTE_MAX;
    record.tries = RUN_TRIES_MAX;
    len = pack_follows(&record, RUN_NOTE_MAX);
    CHECK_EQ_I64(test, follow_layout_and_values(&run_follows_entry, len), EVCAT_VALID);
    record.note_bytes = 0u;
    len = pack_follows(&record, 0u);
    CHECK_EQ_I64(test, follow_layout_and_values(&run_follows_entry, len), EVCAT_OUT_OF_RANGE);
    record.note_bytes = RUN_NOTE_MAX + 1u;
    len = pack_follows(&record, RUN_NOTE_MAX + 1u);
    CHECK_EQ_I64(test, evcat_layout(&run_follows_entry, follow_room, len), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_values(&run_follows_entry, follow_room, len), EVCAT_OUT_OF_RANGE);
    record.note_bytes = 4u;
    len = pack_follows(&record, 5u);
    CHECK_EQ_I64(test, follow_layout_and_values(&run_follows_entry, len), EVCAT_TAIL_MISMATCH);
    record.tries = 0u;
    len = pack_follows(&record, 4u);
    CHECK_EQ_I64(test, follow_layout_and_values(&run_follows_entry, len), EVCAT_OUT_OF_RANGE);
    record.tries = RUN_TRIES_MAX + 1u;
    len = pack_follows(&record, 4u);
    CHECK_EQ_I64(test, follow_layout_and_values(&run_follows_entry, len), EVCAT_OUT_OF_RANGE);
}

static void t_follows_reserved_holds(ctest_t *test) {
    run_follows record = {.run_id = 9u, .parent = 7u, .patch_bytes = 12u, .note_bytes = 4u, .tries = 1u,
                          .reserved = 1u};
    CHECK_EQ_I64(test, follow_layout_and_values(&run_follows_entry, pack_follows(&record, 4u)), EVCAT_NOT_ZERO);
}

static void t_clone_check_valid_and_reserved_hold(ctest_t *test) {
    run_clone_check record = {.run_id = 9u, .patch_bytes = 12u};
    CHECK_EQ_I64(test, follow_layout_and_values(&run_clone_check_entry, pack_clone_check(&record)), EVCAT_VALID);
    for (uint32_t idx = 0; idx < RUN_CLONE_CHECK_RESERVED; idx++) {
        (void)memset(record.reserved, 0, RUN_CLONE_CHECK_RESERVED);
        record.reserved[idx] = 1u;
        CHECK_EQ_I64(test, follow_layout_and_values(&run_clone_check_entry, pack_clone_check(&record)),
                     EVCAT_NOT_ZERO);
    }
}

CTEST_SUITE("run_follow_entries",
            {"the_follow_entries_keep_their_kinds", t_the_follow_entries_keep_their_kinds},
            {"the_follow_entries_keep_their_shapes", t_the_follow_entries_keep_their_shapes},
            {"again_asked_note_and_source_hold", t_again_asked_note_and_source_hold},
            {"again_asked_reserved_holds", t_again_asked_reserved_holds},
            {"follows_note_and_tries_hold", t_follows_note_and_tries_hold},
            {"follows_reserved_holds", t_follows_reserved_holds},
            {"clone_check_valid_and_reserved_hold", t_clone_check_valid_and_reserved_hold})
