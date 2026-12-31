#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evfollow/evfollow.h"
#include "lib/rt/evfollow/tests/evfollow_kit.h"

enum {
    WHOLE_RECORDS = 3,
    WHOLE_BYTES = WHOLE_RECORDS * EVFOLLOW_KIT_EVENT_BYTES,
    WHOLE_GROUP_TOTAL = WHOLE_BYTES + RAWFILE_COMMIT_BYTES,
    FIRST_GROUP_END = RAWFILE_HEADER_BYTES + EVFOLLOW_KIT_EVENT_BYTES + RAWFILE_COMMIT_BYTES
};

static rawfile g_writer;
static rawfile_guard g_guard;
static evfollow g_reader;
static evfollow_kit_list g_list;
static _Alignas(8) unsigned char g_staged[512];
static rawfile_record g_saved_received;

static bool capture_received(void *context, const rawfile_record *record) {
    bool *seen = context;
    if (record->type == RAWFILE_RECEIVED) {
        g_saved_received = *record;
        *seen = true;
    }
    return true;
}

static uint32_t build_staged_group(uint64_t number, uint64_t first_seq) {
    evfollow_kit_commit commit = {0, WHOLE_RECORDS, number, 0};
    uint32_t room = sizeof g_staged;
    uint32_t used = 0;
    uint32_t index;
    for (index = 0; index < WHOLE_RECORDS; index++) {
        used += evfollow_kit_put_event(g_staged + used, room - used, first_seq + index, EVFOLLOW_KIT_PAYLOAD);
    }
    if (!evfollow_kit_file_value(&commit.value)) return 0;
    commit.group_bytes = used;
    return evfollow_kit_put_commit(g_staged + used, &commit) ? used + RAWFILE_COMMIT_BYTES : 0;
}

static void check_prefix_hidden(ctest_t *test, uint32_t total) {
    uint32_t length;
    uint64_t groups = 0;
    evfollow_place before = evfollow_at(&g_reader);
    for (length = 1; length < total; length++) {
        CHECK(test, evfollow_kit_truncate(FIRST_GROUP_END));
        CHECK(test, evfollow_kit_append_raw(g_staged, length));
        g_list.count = 0;
        CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &groups), EVFOLLOW_NONE);
        CHECK_EQ_U64(test, groups, 0);
        CHECK_EQ_U64(test, g_list.count, 0);
        CHECK_EQ_U64(test, evfollow_at(&g_reader).offset, before.offset);
        CHECK_EQ_U64(test, evfollow_at(&g_reader).group, before.group);
        CHECK_EQ_U64(test, evfollow_at(&g_reader).crc, before.crc);
    }
}

static bool simfs_outcome_whole(uint64_t groups, uint32_t count) {
    if (groups == 0 && count == 0) return true;
    return groups == 1 && count == WHOLE_RECORDS;
}

static void check_one_simfs_step(ctest_t *test, uint32_t step) {
    simfs_fault_t die = {SIMFS_FAULT_DIE, step};
    uint64_t groups = 0;
    CHECK(test, evfollow_kit_start(10 + step));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 1, 1, EVFOLLOW_KIT_PAYLOAD));
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    g_list.count = 0;
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &groups), EVFOLLOW_NONE);
    CHECK(test, simfs_fault(evfollow_kit_disk(), &die));
    (void)evfollow_kit_commit_events(&g_writer, 2, WHOLE_RECORDS, EVFOLLOW_KIT_PAYLOAD);
    CHECK(test, simfs_revive(evfollow_kit_disk()));
    g_list.count = 0;
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &groups), EVFOLLOW_NONE);
    CHECK(test, simfs_outcome_whole(groups, g_list.count));
}

static void t_a_group_is_seen_whole_or_not_at_all(ctest_t *test) {
    uint32_t total;
    uint64_t groups = 0;
    uint32_t step;
    CHECK(test, evfollow_kit_start(1));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 1, 1, EVFOLLOW_KIT_PAYLOAD));
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    g_list.count = 0;
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &groups), EVFOLLOW_NONE);
    CHECK_EQ_U64(test, groups, 1);
    CHECK_EQ_U64(test, g_list.count, 1);
    total = build_staged_group(2, 2);
    CHECK_EQ_U64(test, total, WHOLE_GROUP_TOTAL);
    check_prefix_hidden(test, total);
    CHECK(test, evfollow_kit_truncate(FIRST_GROUP_END));
    CHECK(test, evfollow_kit_append_raw(g_staged, total));
    g_list.count = 0;
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &groups), EVFOLLOW_NONE);
    CHECK_EQ_U64(test, groups, 1);
    CHECK_EQ_U64(test, g_list.count, WHOLE_RECORDS);
    CHECK_EQ_U64(test, g_list.items[0].seq, 2);
    CHECK_EQ_U64(test, g_list.items[WHOLE_RECORDS - 1].seq, 1 + WHOLE_RECORDS);
    for (step = 1; step <= 4; step++) check_one_simfs_step(test, step);
}

static void t_a_cut_tail_does_not_disturb_the_reader(ctest_t *test) {
    uint32_t total;
    uint32_t length;
    uint64_t groups = 0;
    CHECK(test, evfollow_kit_start(2));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 1, 1, EVFOLLOW_KIT_PAYLOAD));
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    g_list.count = 0;
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &groups), EVFOLLOW_NONE);
    CHECK_EQ_U64(test, groups, 1);
    total = build_staged_group(2, 2);
    for (length = 1; length < total; length++) {
        CHECK(test, evfollow_kit_append_raw(g_staged, length));
        g_list.count = 0;
        CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &groups), EVFOLLOW_NONE);
        CHECK_EQ_U64(test, groups, 0);
        CHECK(test, evfollow_kit_truncate(FIRST_GROUP_END));
        g_list.count = 0;
        CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &groups), EVFOLLOW_NONE);
        CHECK_EQ_U64(test, groups, 0);
    }
    CHECK(test, evfollow_kit_commit_events(&g_writer, 2, WHOLE_RECORDS, EVFOLLOW_KIT_PAYLOAD));
    g_list.count = 0;
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &groups), EVFOLLOW_NONE);
    CHECK_EQ_U64(test, groups, 1);
    CHECK_EQ_U64(test, g_list.count, WHOLE_RECORDS);
    CHECK_EQ_U64(test, g_list.items[0].seq, 2);
}

static void check_resolve_cases(ctest_t *test, uint32_t origin_crc) {
    unsigned char expected[EVFOLLOW_KIT_PAYLOAD];
    rawfile_record reference;
    evfollow_kit_fill_payload(expected, 1, EVFOLLOW_KIT_PAYLOAD);
    CHECK_EQ_U64(test, evfollow_resolve(&g_reader, &g_saved_received, evfollow_kit_window(),
                                        EVFOLLOW_ORIGIN_WINDOW_BYTES), EVFOLLOW_OK);
    CHECK(test, memcmp(g_saved_received.payload, expected, EVFOLLOW_KIT_PAYLOAD) == 0);
    reference = g_saved_received;
    reference.payload = NULL;
    reference.origin.crc = origin_crc;
    CHECK_EQ_U64(test, evfollow_resolve(&g_reader, &reference, evfollow_kit_window(), EVFOLLOW_ORIGIN_WINDOW_BYTES),
                 EVFOLLOW_OK);
    CHECK(test, memcmp(reference.payload, expected, EVFOLLOW_KIT_PAYLOAD) == 0);
    reference.payload = NULL;
    reference.origin.crc ^= 1u;
    CHECK_EQ_U64(test, evfollow_resolve(&g_reader, &reference, evfollow_kit_window(), EVFOLLOW_ORIGIN_WINDOW_BYTES),
                 EVFOLLOW_CORRUPT);
    CHECK_EQ_U64(test, evfollow_resolve(NULL, &reference, evfollow_kit_window(), EVFOLLOW_ORIGIN_WINDOW_BYTES),
                 EVFOLLOW_ARG);
    evfollow_close(&g_reader);
    CHECK_EQ_U64(test, evfollow_resolve(&g_reader, &reference, evfollow_kit_window(), EVFOLLOW_ORIGIN_WINDOW_BYTES),
                 EVFOLLOW_CLOSED);
}

static const evfollow_visit_ops capture_visit_ops = {.call = capture_received};

static void t_a_received_record_resolves_its_origin(ctest_t *test) {
    rawfile_origin origin = {EVFOLLOW_KIT_SYSTEM, 1, RAWFILE_HEADER_BYTES, 0};
    evfollow_visit visit = {&capture_visit_ops, NULL};
    uint32_t used;
    uint64_t groups = 0;
    bool seen = false;
    visit.context = &seen;
    CHECK(test, evfollow_kit_start(3));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 1, 1, EVFOLLOW_KIT_PAYLOAD));
    CHECK(test, evfollow_kit_read_raw(RAWFILE_HEADER_BYTES, g_staged, 4));
    origin.crc = (uint32_t)g_staged[0] | ((uint32_t)g_staged[1] << 8) | ((uint32_t)g_staged[2] << 16) |
                 ((uint32_t)g_staged[3] << 24);
    used = evfollow_kit_put_received(evfollow_kit_group(), EVFOLLOW_KIT_BUFFER_BYTES, &origin, EVFOLLOW_KIT_PAYLOAD);
    CHECK(test, rawfile_commit(&g_writer, evfollow_kit_group(), used, EVFOLLOW_KIT_BUFFER_BYTES) == RAWFILE_OK);
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, visit, &groups), EVFOLLOW_NONE);
    CHECK(test, seen);
    CHECK_EQ_U64(test, g_saved_received.origin.system, EVFOLLOW_KIT_SYSTEM);
    CHECK_EQ_U64(test, g_saved_received.origin.seq, 1);
    check_resolve_cases(test, origin.crc);
}

static void t_reader_never_writes_or_creates_side_files(ctest_t *test) {
    uint64_t steps_before;
    uint64_t groups = 0;
    CHECK(test, evfollow_kit_start(4));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 1, 2, EVFOLLOW_KIT_PAYLOAD));
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    steps_before = simfs_steps(evfollow_kit_disk());
    g_list.count = 0;
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &groups), EVFOLLOW_NONE);
    CHECK_EQ_U64(test, groups, 1);
    CHECK_EQ_U64(test, simfs_steps(evfollow_kit_disk()), steps_before);
}

static void t_a_foreign_commit_is_ignored(ctest_t *test) {
    evfollow_kit_commit commit = {0, WHOLE_RECORDS, 2, 0};
    uint32_t used = 0;
    uint32_t index;
    uint64_t groups = 0;
    CHECK(test, evfollow_kit_start(5));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 1, 1, EVFOLLOW_KIT_PAYLOAD));
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    g_list.count = 0;
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &groups), EVFOLLOW_NONE);
    for (index = 0; index < WHOLE_RECORDS; index++) {
        used += evfollow_kit_put_event(g_staged + used, (uint32_t)(sizeof g_staged) - used, 2 + index,
                                       EVFOLLOW_KIT_PAYLOAD);
    }
    CHECK(test, evfollow_kit_file_value(&commit.value));
    commit.value ^= 1u;
    commit.group_bytes = used;
    CHECK(test, evfollow_kit_put_commit(g_staged + used, &commit));
    CHECK(test, evfollow_kit_append_raw(g_staged, used + RAWFILE_COMMIT_BYTES));
    g_list.count = 0;
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &groups), EVFOLLOW_NONE);
    CHECK_EQ_U64(test, groups, 0);
    CHECK_EQ_U64(test, g_list.count, 0);
}

static void check_mismatched_commit(ctest_t *test, uint32_t byte_delta, uint32_t record_delta, uint64_t group_delta) {
    evfollow_kit_commit commit = {0, 1, 2, 0};
    uint32_t used;
    uint64_t groups = 0;
    CHECK(test, evfollow_kit_start(6));
    CHECK(test, evfollow_kit_open_writer(&g_writer, &g_guard));
    CHECK(test, evfollow_kit_commit_events(&g_writer, 1, 1, EVFOLLOW_KIT_PAYLOAD));
    CHECK(test, evfollow_kit_open_reader(&g_reader, NULL));
    g_list.count = 0;
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &groups), EVFOLLOW_NONE);
    used = evfollow_kit_put_event(g_staged, sizeof g_staged, 2, EVFOLLOW_KIT_PAYLOAD);
    CHECK(test, used > 0);
    CHECK(test, evfollow_kit_file_value(&commit.value));
    commit.group_bytes = used + byte_delta;
    commit.records = 1 + record_delta;
    commit.number = 2 + group_delta;
    CHECK(test, evfollow_kit_put_commit(g_staged + used, &commit));
    CHECK(test, evfollow_kit_append_raw(g_staged, used + RAWFILE_COMMIT_BYTES));
    g_list.count = 0;
    CHECK_EQ_U64(test, evfollow_read(&g_reader, NULL, evfollow_kit_visit(&g_list), &groups), EVFOLLOW_CORRUPT);
    CHECK_EQ_U64(test, groups, 0);
    CHECK_EQ_U64(test, g_list.count, 0);
}

static void t_a_mismatched_commit_is_refused(ctest_t *test) {
    check_mismatched_commit(test, 8, 0, 0);
    check_mismatched_commit(test, 0, 1, 0);
    check_mismatched_commit(test, 0, 0, 1);
}

CTEST_SUITE("evfollow_whole",
            {"a_group_is_seen_whole_or_not_at_all", t_a_group_is_seen_whole_or_not_at_all},
            {"a_cut_tail_does_not_disturb_the_reader", t_a_cut_tail_does_not_disturb_the_reader},
            {"a_received_record_resolves_its_origin", t_a_received_record_resolves_its_origin},
            {"reader_never_writes_or_creates_side_files", t_reader_never_writes_or_creates_side_files},
            {"a_foreign_commit_is_ignored", t_a_foreign_commit_is_ignored},
            {"a_mismatched_commit_is_refused", t_a_mismatched_commit_is_refused})
