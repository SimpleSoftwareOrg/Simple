#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

static unsigned char disk_room[RUN_DISK_SIZE_BYTES + RUN_DISK_PATH_MAX + 8u];
static unsigned char disk_same_room[RUN_DISK_SAME_BYTES + RUN_DISK_SAME_TAIL_MAX + 16u];

static evcat_validity disk_layout_and_values(const ev_entry *entry, const unsigned char *payload, uint32_t len) {
    evcat_validity layout = evcat_layout(entry, payload, len);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, len);
}

static uint32_t pack_disk_free(const run_disk_free *record, uint32_t tail_bytes) {
    memcpy(disk_room, record, sizeof *record);
    memset(disk_room + sizeof *record, 'a', tail_bytes);
    return (uint32_t)sizeof *record + tail_bytes;
}

static uint32_t pack_disk_size(const run_disk_size *record, uint32_t tail_bytes) {
    memcpy(disk_room, record, sizeof *record);
    memset(disk_room + sizeof *record, 'b', tail_bytes);
    return (uint32_t)sizeof *record + tail_bytes;
}

static uint32_t pack_disk_same(const run_disk_same *record, uint64_t fill_number, uint32_t tail_bytes) {
    run_disk_seen seen = {.number = fill_number};
    memcpy(disk_same_room, record, sizeof *record);
    for (uint32_t offset = 0; offset + sizeof seen <= tail_bytes; offset += (uint32_t)sizeof seen) {
        memcpy(disk_same_room + sizeof *record + offset, &seen, sizeof seen);
    }
    return (uint32_t)sizeof *record + tail_bytes;
}

static void t_the_disk_entries_keep_their_kinds(ctest_t *test) {
    const uint32_t base = RUN_SCOPE * EV_SCOPE_KINDS;
    CHECK_EQ_U64(test, factory_run_catalog.entry_count, 73u);
    CHECK_EQ_U64(test, RUN_DISK_FREE, 12357u);
    CHECK_EQ_U64(test, RUN_DISK_SIZE, 12358u);
    CHECK_EQ_U64(test, RUN_DISK_SAME, 12359u);
    CHECK_EQ_U64(test, RUN_DISK_WATCH, 12360u);
    CHECK(test, factory_run_catalog.entries[RUN_DISK_FREE - base] == &run_disk_free_entry);
    CHECK(test, factory_run_catalog.entries[RUN_DISK_SIZE - base] == &run_disk_size_entry);
    CHECK(test, factory_run_catalog.entries[RUN_DISK_SAME - base] == &run_disk_same_entry);
    CHECK(test, factory_run_catalog.entries[RUN_DISK_WATCH - base] == &run_disk_watch_entry);
}

static void t_the_disk_entries_keep_their_shapes(ctest_t *test) {
    CHECK(test, run_disk_free_entry.border == EV_EXTERNAL);
    CHECK(test, run_disk_free_entry.use == EV_CONSUMED);
    CHECK(test, run_disk_size_entry.border == EV_EXTERNAL);
    CHECK(test, run_disk_size_entry.use == EV_CONSUMED);
    CHECK(test, run_disk_same_entry.border == EV_EXTERNAL);
    CHECK(test, run_disk_same_entry.use == EV_CONSUMED);
    CHECK_EQ_U64(test, run_disk_free_entry.fixed_bytes, 32u);
    CHECK_EQ_U64(test, run_disk_free_entry.tail_max_bytes, 64u);
    CHECK_EQ_U64(test, run_disk_size_entry.fixed_bytes, 64u);
    CHECK_EQ_U64(test, run_disk_size_entry.tail_max_bytes, 48u);
    CHECK_EQ_U64(test, run_disk_same_entry.fixed_bytes, 8u);
    CHECK_EQ_U64(test, run_disk_same_entry.tail_record_bytes, 8u);
    CHECK_EQ_U64(test, run_disk_same_entry.tail_max_bytes, 512u);
    CHECK(test, run_disk_free_entry.tail == EV_TAIL_TEXT);
    CHECK(test, run_disk_size_entry.tail == EV_TAIL_TEXT);
    CHECK(test, run_disk_same_entry.tail == EV_TAIL_RECORDS);
}

static void t_disk_free_bounds_hold(ctest_t *test) {
    run_disk_free record = {.path_bytes = 1u, .root = 0u, .state = RUN_DISK_STATE_WHOLE, .level = RUN_DISK_ENOUGH};
    uint32_t len = pack_disk_free(&record, 1u);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_free_entry, disk_room, len), EVCAT_VALID);
    record = (run_disk_free){.free = UINT64_MAX, .size = UINT64_MAX, .floor = UINT64_MAX, .path_bytes = RUN_DISK_PATH_MAX,
                             .root = RUN_DISK_ROOT_MAX, .state = RUN_DISK_STATE_GONE, .level = RUN_DISK_BELOW};
    len = pack_disk_free(&record, RUN_DISK_PATH_MAX);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_free_entry, disk_room, len), EVCAT_VALID);
    record.path_bytes = 0u;
    len = pack_disk_free(&record, 0u);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_free_entry, disk_room, len), EVCAT_OUT_OF_RANGE);
    record.path_bytes = RUN_DISK_PATH_MAX + 1u;
    len = pack_disk_free(&record, RUN_DISK_PATH_MAX + 1u);
    CHECK_EQ_I64(test, evcat_layout(&run_disk_free_entry, disk_room, len), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_values(&run_disk_free_entry, disk_room, len), EVCAT_OUT_OF_RANGE);
    record.path_bytes = 1u;
    record.root = RUN_DISK_ROOT_MAX + 1u;
    len = pack_disk_free(&record, 1u);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_free_entry, disk_room, len), EVCAT_OUT_OF_RANGE);
    record.root = 0u;
    record.state = RUN_DISK_STATE_FOUND;
    len = pack_disk_free(&record, 1u);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_free_entry, disk_room, len), EVCAT_OUT_OF_RANGE);
    record.state = RUN_DISK_STATE_WHOLE;
    record.level = RUN_DISK_BELOW + 1u;
    len = pack_disk_free(&record, 1u);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_free_entry, disk_room, len), EVCAT_OUT_OF_RANGE);
}

static void t_disk_free_reserved_and_tail_hold(ctest_t *test) {
    run_disk_free record = {.path_bytes = 4u, .root = 1u, .state = RUN_DISK_STATE_WHOLE, .level = RUN_DISK_WARNING};
    for (uint32_t idx = 0; idx < RUN_DISK_FREE_RESERVED; idx++) {
        memset(record.reserved, 0, sizeof record.reserved);
        record.reserved[idx] = 1u;
        CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_free_entry, disk_room, pack_disk_free(&record, 4u)),
                     EVCAT_NOT_ZERO);
    }
    memset(record.reserved, 0, sizeof record.reserved);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_free_entry, disk_room, pack_disk_free(&record, 3u)),
                 EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_free_entry, disk_room, pack_disk_free(&record, 5u)),
                 EVCAT_TAIL_MISMATCH);
}

static void t_disk_size_bounds_hold(ctest_t *test) {
    run_disk_size record = {.newest_us = INT64_MIN, .name_bytes = 0u, .state = RUN_DISK_STATE_WHOLE};
    uint32_t len = pack_disk_size(&record, 0u);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_size_entry, disk_room, len), EVCAT_VALID);
    record = (run_disk_size){.number = UINT64_MAX, .bytes = UINT64_MAX, .rebuild_bytes = UINT64_MAX,
                             .entries = UINT64_MAX, .newest_us = INT64_MAX, .run_id = UINT64_MAX,
                             .took_ms = UINT32_MAX, .name_bytes = RUN_DISK_NAME_MAX, .root = RUN_DISK_ROOT_MAX,
                             .state = RUN_DISK_STATE_FOUND, .label = RUN_DISK_LABEL_KEEP, .reason = UINT8_MAX,
                             .hidden = 1u, .cut = 1u};
    len = pack_disk_size(&record, RUN_DISK_NAME_MAX);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_size_entry, disk_room, len), EVCAT_VALID);
    record.name_bytes = RUN_DISK_NAME_MAX + 1u;
    len = pack_disk_size(&record, RUN_DISK_NAME_MAX + 1u);
    CHECK_EQ_I64(test, evcat_layout(&run_disk_size_entry, disk_room, len), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_values(&run_disk_size_entry, disk_room, len), EVCAT_OUT_OF_RANGE);
    record.name_bytes = 1u;
    record.root = RUN_DISK_ROOT_MAX + 1u;
    len = pack_disk_size(&record, 1u);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_size_entry, disk_room, len), EVCAT_OUT_OF_RANGE);
    record.root = 0u;
    record.state = RUN_DISK_STATE_FOUND + 1u;
    len = pack_disk_size(&record, 1u);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_size_entry, disk_room, len), EVCAT_OUT_OF_RANGE);
}

static void t_disk_size_flags_reserved_and_tail_hold(ctest_t *test) {
    run_disk_size record = {.name_bytes = 5u, .label = RUN_DISK_LABEL_KEEP + 1u};
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_size_entry, disk_room, pack_disk_size(&record, 5u)),
                 EVCAT_OUT_OF_RANGE);
    record.label = RUN_DISK_LABEL_UNKNOWN;
    record.hidden = 2u;
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_size_entry, disk_room, pack_disk_size(&record, 5u)),
                 EVCAT_OUT_OF_RANGE);
    record.hidden = 0u;
    record.cut = 2u;
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_size_entry, disk_room, pack_disk_size(&record, 5u)),
                 EVCAT_OUT_OF_RANGE);
    record.cut = 0u;
    for (uint32_t idx = 0; idx < RUN_DISK_SIZE_RESERVED; idx++) {
        memset(record.reserved, 0, sizeof record.reserved);
        record.reserved[idx] = 1u;
        CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_size_entry, disk_room, pack_disk_size(&record, 5u)),
                     EVCAT_NOT_ZERO);
    }
    memset(record.reserved, 0, sizeof record.reserved);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_size_entry, disk_room, pack_disk_size(&record, 4u)),
                 EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_size_entry, disk_room, pack_disk_size(&record, 6u)),
                 EVCAT_TAIL_MISMATCH);
}

static void t_disk_same_bounds_reserved_and_tail_hold(ctest_t *test) {
    run_disk_same record = {.records = 1u};
    uint32_t len = pack_disk_same(&record, 0u, (uint32_t)sizeof(run_disk_seen));
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_same_entry, disk_same_room, len), EVCAT_VALID);
    record.records = RUN_DISK_SAME_MAX;
    len = pack_disk_same(&record, UINT64_MAX, RUN_DISK_SAME_TAIL_MAX);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_same_entry, disk_same_room, len), EVCAT_VALID);
    record.records = 0u;
    len = pack_disk_same(&record, 0u, 0u);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_same_entry, disk_same_room, len), EVCAT_OUT_OF_RANGE);
    record.records = RUN_DISK_SAME_MAX + 1u;
    len = pack_disk_same(&record, 1u, (RUN_DISK_SAME_MAX + 1u) * (uint32_t)sizeof(run_disk_seen));
    CHECK_EQ_I64(test, evcat_layout(&run_disk_same_entry, disk_same_room, len), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_values(&run_disk_same_entry, disk_same_room, len), EVCAT_OUT_OF_RANGE);
    record.records = 2u;
    for (uint32_t idx = 0; idx < RUN_DISK_SAME_RESERVED; idx++) {
        memset(record.reserved, 0, sizeof record.reserved);
        record.reserved[idx] = 1u;
        len = pack_disk_same(&record, 3u, 2u * (uint32_t)sizeof(run_disk_seen));
        CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_same_entry, disk_same_room, len), EVCAT_NOT_ZERO);
    }
    memset(record.reserved, 0, sizeof record.reserved);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_same_entry, disk_same_room, pack_disk_same(&record, 3u, 15u)),
                 EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_same_entry, disk_same_room, pack_disk_same(&record, 3u, 17u)),
                 EVCAT_TAIL_MISMATCH);
}

static void t_disk_watch_has_no_bound_and_checks_reserved(ctest_t *test) {
    static const uint8_t values[] = {0u, 1u, 2u, 3u, 4u, 255u};
    run_disk_watch record = {0};
    CHECK(test, run_disk_watch_entry.border == EV_EXTERNAL);
    CHECK(test, run_disk_watch_entry.use == EV_CONSUMED);
    CHECK_EQ_U64(test, run_disk_watch_entry.fixed_bytes, 8u);
    CHECK_EQ_U64(test, run_disk_watch_entry.tail_max_bytes, 0u);
    for (uint32_t idx = 0; idx < sizeof values; idx++) {
        record = (run_disk_watch){.watch = values[idx]};
        memcpy(disk_room, &record, sizeof record);
        CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_watch_entry, disk_room, sizeof record), EVCAT_VALID);
    }
    record = (run_disk_watch){.watch = RUN_DISK_WATCH_ON};
    record.reserved[RUN_DISK_WATCH_RESERVED - 1u] = 1u;
    memcpy(disk_room, &record, sizeof record);
    CHECK_EQ_I64(test, disk_layout_and_values(&run_disk_watch_entry, disk_room, sizeof record), EVCAT_NOT_ZERO);
}

CTEST_SUITE("run_disk_entries",
            {"the_disk_entries_keep_their_kinds", t_the_disk_entries_keep_their_kinds},
            {"the_disk_entries_keep_their_shapes", t_the_disk_entries_keep_their_shapes},
            {"disk_free_bounds_hold", t_disk_free_bounds_hold},
            {"disk_free_reserved_and_tail_hold", t_disk_free_reserved_and_tail_hold},
            {"disk_size_bounds_hold", t_disk_size_bounds_hold},
            {"disk_size_flags_reserved_and_tail_hold", t_disk_size_flags_reserved_and_tail_hold},
            {"disk_same_bounds_reserved_and_tail_hold", t_disk_same_bounds_reserved_and_tail_hold},
            {"disk_watch_has_no_bound_and_checks_reserved", t_disk_watch_has_no_bound_and_checks_reserved})
