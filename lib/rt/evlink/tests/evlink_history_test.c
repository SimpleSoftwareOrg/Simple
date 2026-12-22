#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

enum { RECORDS_CAP = 256, CLOCK_START_US = 1000000, MARKER_AT = 2 };

static kit_host g_host;
static kit_record g_records[RECORDS_CAP];
static uint32_t g_count;

static void listed_late(ctest_t *test) {
    CHECK(test, link_kit_start());
    g_host.clock_us = CLOCK_START_US;
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_pair_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_refuse(&g_host, ALPHA, BETA + 1u), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 3);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_marked_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 3);
}

static void open_flagged(ctest_t *test) {
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_mark_backfill_application)), EVLINK_OK);
}

static void collect(ctest_t *test) {
    g_count = evlink_kit_records(g_records, RECORDS_CAP);
    CHECK(test, g_count != UINT32_MAX);
}

static uint32_t times_received(uint64_t origin) {
    uint32_t count = 0;
    uint32_t index;
    for (index = 0; index < g_count; index++) {
        const kit_record *record = &g_records[index];
        bool into_beta = record->type == RAWFILE_RECEIVED && record->system == BETA + 1u;
        if (into_beta && record->origin.offset == origin) count++;
    }
    return count;
}

static bool each_once(void) {
    uint32_t index;
    for (index = 0; index < g_count; index++) {
        const kit_record *record = &g_records[index];
        if (record->type != RAWFILE_EVENT || record->system != ALPHA + 1u) continue;
        if (times_received(record->offset) != 1) return false;
    }
    return true;
}

static void check_replay(ctest_t *test) {
    CHECK_EQ_U64(test, link_kit_replay(&g_host, kit_plan(0, &pair_mark_backfill_application)), EVLINK_OK);
}

static void t_history_reaches_every_record_once(ctest_t *test) {
    listed_late(test);
    open_flagged(test);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 3);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 3);
    collect(test);
    CHECK(test, each_once());
    check_replay(test);
}

static void t_history_does_not_deliver_a_refusal_twice(ctest_t *test) {
    uint32_t index;
    uint32_t refusals = 0;
    listed_late(test);
    open_flagged(test);
    CHECK_EQ_U64(test, kit_refuse(&g_host, ALPHA, BETA + 1u), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 3);
    collect(test);
    for (index = 0; index < g_count; index++) {
        const kit_record *record = &g_records[index];
        if (record->type != RAWFILE_EVENT || record->kind != EV_KIND_STEP_REFUSED) continue;
        CHECK_EQ_U64(test, times_received(record->offset), 1);
        refusals++;
    }
    CHECK_EQ_U64(test, refusals, 2);
    check_replay(test);
}

static void t_history_goes_on_after_a_crash(ctest_t *test) {
    listed_late(test);
    open_flagged(test);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 1), RAWFILE_OK);
    open_flagged(test);
    CHECK_EQ_U64(test, g_host.links.route_count, 3);
    CHECK_EQ_U64(test, g_host.links.routes[MARKER_AT].into_kind, EV_NO_KIND);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 1);
    collect(test);
    CHECK(test, each_once());
    check_replay(test);
}

static void t_history_goes_on_under_a_build_without_the_flag(ctest_t *test) {
    listed_late(test);
    open_flagged(test);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_marked_application)), EVLINK_OK);
    CHECK_EQ_U64(test, g_host.links.route_count, 3);
    CHECK(test, g_host.links.routes[MARKER_AT].carried);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 1);
    collect(test);
    CHECK(test, each_once());
    check_replay(test);
}

static void t_history_done_closes_the_marker(ctest_t *test) {
    listed_late(test);
    open_flagged(test);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    open_flagged(test);
    CHECK_EQ_U64(test, g_host.links.route_count, 3);
    CHECK_EQ_U64(test, g_host.links.routes[1].since, 64);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_marked_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
    open_flagged(test);
    CHECK_EQ_U64(test, g_host.links.route_count, 3);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
    collect(test);
    CHECK(test, each_once());
    check_replay(test);
}

static void t_a_later_flag_redelivers_nothing(ctest_t *test) {
    listed_late(test);
    open_flagged(test);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    open_flagged(test);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_both_backfill_application)), EVLINK_OK);
    CHECK_EQ_U64(test, g_host.links.route_count, 3);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_both_backfill_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
    collect(test);
    CHECK(test, each_once());
    CHECK_EQ_U64(test, link_kit_replay(&g_host, kit_plan(1, &pair_both_backfill_application)), EVLINK_OK);
}

static void both_listed_late(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_routeless_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_marked_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 2);
}

static void t_a_second_history_leaves_a_closed_one_shut(ctest_t *test) {
    both_listed_late(test);
    open_flagged(test);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 2);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    open_flagged(test);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_both_backfill_application)), EVLINK_OK);
    CHECK_EQ_U64(test, g_host.links.route_count, 4);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 2);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_both_backfill_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
    collect(test);
    CHECK(test, each_once());
    CHECK_EQ_U64(test, link_kit_replay(&g_host, kit_plan(1, &pair_both_backfill_application)), EVLINK_OK);
}

static bool later(const kit_record *record, const kit_record *kept) {
    return kept == NULL || record->time_us >= kept->time_us;
}

static void fold_marks(const kit_record **newest, const kit_record **last) {
    uint32_t index;
    for (index = 0; index < g_count; index++) {
        const kit_record *record = &g_records[index];
        if (record->type != RAWFILE_RECEIVED || record->kind != BETA_MARK) continue;
        if (later(record, *newest)) *newest = record;
        *last = record;
    }
}

static const kit_record *last_mark_event(void) {
    const kit_record *latest = NULL;
    uint32_t index;
    for (index = 0; index < g_count; index++) {
        if (g_records[index].type == RAWFILE_EVENT && g_records[index].kind == ALPHA_MARK) latest = &g_records[index];
    }
    return latest;
}

static void t_history_folded_by_newest_time_ends_latest(ctest_t *test) {
    const kit_record *newest = NULL;
    const kit_record *last = NULL;
    const kit_record *latest;
    listed_late(test);
    open_flagged(test);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    collect(test);
    fold_marks(&newest, &last);
    latest = last_mark_event();
    CHECK(test, latest != NULL && newest != NULL && last != NULL);
    CHECK_EQ_U64(test, newest->origin.offset, latest->offset);
    CHECK(test, last->origin.offset < latest->offset);
}

static uint64_t imported_then_listed(ctest_t *test) {
    uint64_t imported;
    CHECK(test, link_kit_start());
    g_host.clock_us = 0;
    g_host.timeless = true;
    CHECK_EQ_U64(test, kit_create_import(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_end_import(&g_host, 2), RAWFILE_OK);
    imported = rawfile_synced_end(&g_host.file);
    g_host.timeless = false;
    g_host.clock_us = CLOCK_START_US;
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_pair_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_marked_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 1);
    return imported;
}

static bool kind_received(uint16_t kind, uint32_t times, uint64_t below) {
    uint32_t index;
    for (index = 0; index < g_count; index++) {
        const kit_record *record = &g_records[index];
        if (record->type != RAWFILE_EVENT || record->system != ALPHA + 1u || record->kind != kind) continue;
        if (record->offset < below && times_received(record->offset) != times) return false;
    }
    return true;
}

static void check_imported_once(ctest_t *test, uint64_t imported) {
    collect(test);
    CHECK(test, kind_received(ALPHA_MARK, 1, UINT64_MAX));
    CHECK(test, kind_received(ALPHA_NOTE, 0, imported));
    check_replay(test);
}

static void t_imported_records_reach_a_flagged_route_once(ctest_t *test) {
    uint64_t imported = imported_then_listed(test);
    open_flagged(test);
    CHECK_EQ_U64(test, g_host.links.targets[BETA].next, 64);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 2);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 2);
    open_flagged(test);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
    check_imported_once(test, imported);
}

static void t_imported_history_goes_on_after_a_crash(ctest_t *test) {
    uint64_t imported = imported_then_listed(test);
    open_flagged(test);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 1), RAWFILE_OK);
    open_flagged(test);
    CHECK(test, g_host.links.targets[BETA].next < imported);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 1);
    check_imported_once(test, imported);
}

static void t_imported_history_survives_rollback_and_roll_forward(ctest_t *test) {
    uint64_t imported = imported_then_listed(test);
    open_flagged(test);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_marked_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 1);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_marked_application)), EVLINK_OK);
    open_flagged(test);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 1);
    check_imported_once(test, imported);
}

static void t_a_plain_route_never_starts_below_the_import(ctest_t *test) {
    uint64_t imported = imported_then_listed(test);
    open_flagged(test);
    CHECK_EQ_U64(test, g_host.links.routes[0].from_kind, ALPHA_NOTE);
    CHECK(test, g_host.links.routes[0].since >= imported);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    open_flagged(test);
    CHECK(test, g_host.links.routes[0].since >= imported);
    collect(test);
    CHECK(test, kind_received(ALPHA_NOTE, 0, imported));
    check_replay(test);
}

static void t_an_imported_fact_loses_to_a_later_live_one(ctest_t *test) {
    const kit_record *newest = NULL;
    const kit_record *last = NULL;
    uint64_t imported = imported_then_listed(test);
    open_flagged(test);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    collect(test);
    fold_marks(&newest, &last);
    CHECK(test, newest != NULL && last != NULL);
    CHECK(test, newest->origin.offset > imported && newest->time_us >= CLOCK_START_US);
    CHECK(test, last->origin.offset < imported && last->time_us == 0);
    check_replay(test);
}

static void t_a_done_mark_over_plain_records_replays(ctest_t *test) {
    uint64_t imported = imported_then_listed(test);
    open_flagged(test);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    open_flagged(test);
    CHECK_EQ_U64(test, g_host.links.routes[MARKER_AT].since, 64);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 1);
    check_imported_once(test, imported);
}

static void t_a_plain_route_retired_in_the_catch_up_drops_nothing(ctest_t *test) {
    listed_late(test);
    open_flagged(test);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_note_retired_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 1);
    collect(test);
    CHECK(test, kind_received(ALPHA_MARK, 1, UINT64_MAX));
    CHECK_EQ_U64(test, link_kit_replay(&g_host, kit_plan(1, &pair_note_retired_application)), EVLINK_OK);
}

static void t_the_history_route_retired_in_the_catch_up_is_dropped(ctest_t *test) {
    listed_late(test);
    open_flagged(test);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_retiring_application)), EVLINK_DROPPED);
}

static void t_a_relisted_route_leaves_its_closed_marker_shut(ctest_t *test) {
    listed_late(test);
    open_flagged(test);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    open_flagged(test);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &pair_retiring_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    open_flagged(test);
    CHECK_EQ_U64(test, g_host.links.routes[MARKER_AT].since, 64);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_MARK, 1), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, g_host.delivered, 1);
    open_flagged(test);
    CHECK(test, g_host.links.routes[1].since > 64);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, BETA), 0);
    collect(test);
    CHECK(test, kind_received(ALPHA_NOTE, 1, UINT64_MAX));
    check_replay(test);
}

static uint32_t received_into(uint16_t target) {
    uint32_t count = 0;
    uint32_t index;
    for (index = 0; index < g_count; index++) {
        if (g_records[index].type == RAWFILE_RECEIVED && g_records[index].system == target + 1u) count++;
    }
    return count;
}

static void t_a_new_target_takes_the_imported_range_once(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, kit_create_import(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 3), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_end_import(&g_host, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_pair_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_emit(&g_host, ALPHA, ALPHA_NOTE, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, BETA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &evlink_trio_backfill_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, GAMMA), 5);
    CHECK_EQ_U64(test, kit_deliver(&g_host, GAMMA, 2), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &evlink_trio_backfill_application)), EVLINK_OK);
    CHECK_EQ_U64(test, kit_deliver(&g_host, GAMMA, 16), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &evlink_trio_backfill_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_pending(&g_host.links, GAMMA), 0);
    collect(test);
    CHECK_EQ_U64(test, received_into(GAMMA), 5);
    CHECK_EQ_U64(test, received_into(BETA), 2);
    CHECK_EQ_U64(test, link_kit_replay(&g_host, kit_plan(1, &evlink_trio_backfill_application)), EVLINK_OK);
}

static void t_a_marker_takes_the_last_route_row(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, wide_earlier_application())), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, wide_history_application(511, 1))), EVLINK_OK);
    CHECK_EQ_U64(test, g_host.links.route_count, 512);
    CHECK_EQ_U64(test, g_host.links.routes[511].into_kind, EV_NO_KIND);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, wide_history_application(511, 1))), EVLINK_OK);
    CHECK_EQ_U64(test, g_host.links.route_count, 512);
}

static void t_a_marker_past_the_last_route_row_refuses_the_open(ctest_t *test) {
    uint64_t size;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, wide_earlier_application())), EVLINK_OK);
    size = link_kit_file_size();
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, wide_history_application(511, 2))), EVLINK_BACKFILL);
    CHECK_EQ_U64(test, link_kit_file_size(), size);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, wide_earlier_application())), EVLINK_OK);
}

CTEST_SUITE("evlink_history", {"history_reaches_every_record_once", t_history_reaches_every_record_once},
            {"history_does_not_deliver_a_refusal_twice", t_history_does_not_deliver_a_refusal_twice},
            {"history_goes_on_after_a_crash", t_history_goes_on_after_a_crash},
            {"history_goes_on_under_a_build_without_the_flag", t_history_goes_on_under_a_build_without_the_flag},
            {"history_done_closes_the_marker", t_history_done_closes_the_marker},
            {"a_later_flag_redelivers_nothing", t_a_later_flag_redelivers_nothing},
            {"a_second_history_leaves_a_closed_one_shut", t_a_second_history_leaves_a_closed_one_shut},
            {"history_folded_by_newest_time_ends_latest", t_history_folded_by_newest_time_ends_latest},
            {"imported_records_reach_a_flagged_route_once", t_imported_records_reach_a_flagged_route_once},
            {"imported_history_goes_on_after_a_crash", t_imported_history_goes_on_after_a_crash},
            {"imported_history_survives_rollback_and_roll_forward", t_imported_history_survives_rollback_and_roll_forward},
            {"a_plain_route_never_starts_below_the_import", t_a_plain_route_never_starts_below_the_import},
            {"an_imported_fact_loses_to_a_later_live_one", t_an_imported_fact_loses_to_a_later_live_one},
            {"a_done_mark_over_plain_records_replays", t_a_done_mark_over_plain_records_replays},
            {"a_plain_route_retired_in_the_catch_up_drops_nothing", t_a_plain_route_retired_in_the_catch_up_drops_nothing},
            {"the_history_route_retired_in_the_catch_up_is_dropped", t_the_history_route_retired_in_the_catch_up_is_dropped},
            {"a_relisted_route_leaves_its_closed_marker_shut", t_a_relisted_route_leaves_its_closed_marker_shut},
            {"a_marker_takes_the_last_route_row", t_a_marker_takes_the_last_route_row},
            {"a_marker_past_the_last_route_row_refuses_the_open", t_a_marker_past_the_last_route_row_refuses_the_open},
            {"a_new_target_takes_the_imported_range_once", t_a_new_target_takes_the_imported_range_once})
