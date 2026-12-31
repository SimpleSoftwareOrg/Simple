#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/history_before_raw.h"
#include "lib/rt/evlink/shut_before_raw.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"
#include "lib/rt/evlink/tests/link_rows.h"

enum { GATE_RECORDS = 256, GATE_FILE_BYTES = 32768, GATE_MARKER_AT = 2, GATE_FIRST = 64 };

static kit_host g_host;
static kit_record g_records[GATE_RECORDS];
static unsigned char g_file[GATE_FILE_BYTES];

static void open_with(ctest_t *test, const ev_application *application) {
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, application)), EVLINK_OK);
}

static void emit(ctest_t *test, uint16_t kind, uint32_t count) {
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, kind, count), RAWFILE_OK);
}

static void deliver(ctest_t *test, uint32_t most, uint32_t taken) {
    uint32_t before = g_host.delivered;
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, most), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered - before, taken);
}

static uint32_t gate_taken(uint32_t count, uint64_t origin) {
    uint32_t taken = 0;
    uint32_t index;
    for (index = 0; index < count; index++) {
        const kit_record *record = &g_records[index];
        if (record->type != RAWFILE_RECEIVED || record->system != BETA + 1u) continue;
        taken += record->origin.offset == origin;
    }
    return taken;
}

static void expect_each_taken_once(ctest_t *test, uint32_t events) {
    uint32_t count = evlink_kit_records(g_records, GATE_RECORDS);
    uint32_t found = 0;
    uint32_t index;
    CHECK(test, count != UINT32_MAX);
    for (index = 0; index < count && count != UINT32_MAX; index++) {
        if (g_records[index].type != RAWFILE_EVENT) continue;
        CHECK_EQ_U64(test, gate_taken(count, g_records[index].offset), 1);
        found++;
    }
    CHECK_EQ_U64(test, found, events);
    CHECK_EQ_U64(test, link_kit_replay(&g_host, kit_plan(0, &pair_mark_backfill_application)), EVLINK_OK);
}

static void untouched_target(ctest_t *test) {
    CHECK(test, link_kit_start());
    open_with(test, &evlink_pair_application);
    emit(test, ALPHA_MARK, 3);
}

static void t_a_target_that_took_nothing_takes_the_history_once(ctest_t *test) {
    untouched_target(test);
    open_with(test, &pair_mark_backfill_application);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 3);
    emit(test, ALPHA_MARK, 1);
    deliver(test, 16, 4);
    open_with(test, &pair_mark_backfill_application);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
    CHECK_EQ_U64(test, g_host.links.route_count, 3);
    expect_each_taken_once(test, 4);
}

static void t_the_history_goes_on_after_a_restart_at_any_point(ctest_t *test) {
    untouched_target(test);
    open_with(test, &pair_mark_backfill_application);
    open_with(test, &pair_mark_backfill_application);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 3);
    deliver(test, 1, 1);
    open_with(test, &pair_mark_backfill_application);
    deliver(test, 1, 1);
    open_with(test, &pair_marked_application);
    deliver(test, 16, 1);
    open_with(test, &pair_mark_backfill_application);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
    expect_each_taken_once(test, 3);
}

static void t_records_still_waiting_come_with_the_history_in_order(ctest_t *test) {
    untouched_target(test);
    emit(test, ALPHA_NOTE, 2);
    open_with(test, &evlink_pair_application);
    emit(test, ALPHA_MARK, 1);
    open_with(test, &pair_mark_backfill_application);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 6);
    deliver(test, 4, 4);
    open_with(test, &pair_mark_backfill_application);
    deliver(test, 16, 2);
    expect_each_taken_once(test, 6);
}

static void t_a_route_listed_before_its_flag_takes_the_history_once(ctest_t *test) {
    untouched_target(test);
    open_with(test, &pair_marked_application);
    emit(test, ALPHA_MARK, 1);
    open_with(test, &pair_mark_backfill_application);
    deliver(test, 16, 4);
    expect_each_taken_once(test, 4);
}

static bool put_file(const unsigned char *bytes, size_t size) {
    ports_kfs_t port = simfs_port(link_kit_fs());
    return port.ops->replace(port.ctx, core_str_from_cstr("links"), (ports_bytes_t){bytes, size}, RAWFILE_FILE_MODE) == PORTS_KFS_OK;
}

static void expect_file(ctest_t *test, const unsigned char *bytes, size_t size) {
    CHECK_EQ_U64(test, link_kit_file_size(), size);
    CHECK(test, size <= sizeof g_file && evlink_kit_read(0, g_file, (uint32_t)size));
    CHECK(test, link_rows_file_before(g_file, (uint32_t)size));
    CHECK_EQ_MEM(test, g_file, size, bytes, size);
}

static uint64_t last_open_at(void) {
    uint32_t count = evlink_kit_records(g_records, GATE_RECORDS);
    uint64_t offset = 0;
    uint32_t index;
    for (index = 0; index < count && count != UINT32_MAX; index++) {
        if (g_records[index].type == RAWFILE_OPEN) offset = g_records[index].group;
    }
    return offset;
}

static void t_a_gate_the_earlier_build_shut_stays_shut(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK(test, put_file(shut_before_raw, shut_before_raw_len));
    CHECK(test, kit_truncate_file(last_open_at()));
    open_with(test, &pair_mark_backfill_application);
    expect_file(test, shut_before_raw, shut_before_raw_len);
    CHECK_EQ_U64(test, g_host.links.routes[GATE_MARKER_AT].since, GATE_FIRST);
    CHECK(test, g_host.links.routes[1].since > GATE_FIRST);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
    emit(test, ALPHA_MARK, 1);
    deliver(test, 16, 1);
    CHECK_EQ_U64(test, link_kit_replay(&g_host, kit_plan(0, &pair_mark_backfill_application)), EVLINK_OK);
}

static void t_other_histories_are_written_as_the_earlier_build_wrote_them(ctest_t *test) {
    CHECK(test, link_kit_start());
    open_with(test, &evlink_pair_application);
    emit(test, ALPHA_MARK, 2);
    emit(test, ALPHA_NOTE, 2);
    deliver(test, 16, 2);
    open_with(test, &pair_mark_backfill_application);
    deliver(test, 1, 1);
    open_with(test, &pair_mark_backfill_application);
    emit(test, ALPHA_MARK, 1);
    deliver(test, 16, 2);
    open_with(test, &pair_mark_backfill_application);
    expect_file(test, history_before_raw, history_before_raw_len);
}

CTEST_SUITE("evlink_gate",
            {"a_target_that_took_nothing_takes_the_history_once", t_a_target_that_took_nothing_takes_the_history_once},
            {"the_history_goes_on_after_a_restart_at_any_point", t_the_history_goes_on_after_a_restart_at_any_point},
            {"records_still_waiting_come_with_the_history_in_order",
             t_records_still_waiting_come_with_the_history_in_order},
            {"a_route_listed_before_its_flag_takes_the_history_once",
             t_a_route_listed_before_its_flag_takes_the_history_once},
            {"a_gate_the_earlier_build_shut_stays_shut", t_a_gate_the_earlier_build_shut_stays_shut},
            {"other_histories_are_written_as_the_earlier_build_wrote",
             t_other_histories_are_written_as_the_earlier_build_wrote_them})
