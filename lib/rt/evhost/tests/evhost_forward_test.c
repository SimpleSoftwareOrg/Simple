#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"
#include "lib/rt/evreplay/evreplay.h"

enum { FILE_CAP = 262144, REPLAY_MEMORY = 1024 * 1024, REPLAY_SCRATCH = 64, REPLAY_ROWS = 64 };

static evhost_config config;
static evhost_report report;
static unsigned char g_before[FILE_CAP];
static unsigned char g_after[FILE_CAP];
static evreplay replay;

static evreplay_rc replay_as(const ev_application *application, bool fold_only, evreplay_report *replayed) {
    static rawfile_guard guard;
    static _Alignas(8) unsigned char memory[REPLAY_MEMORY];
    static _Alignas(8) unsigned char scratch[REPLAY_SCRATCH];
    static evplan_kind kinds[REPLAY_ROWS];
    static evplan_ref refs[REPLAY_ROWS];
    static evplan_instance instances[8];
    evreplay_config replay_config = {.application = application, .file_name = core_str_from_cstr("events"),
                                     .guard = &guard, .tables = {kinds, REPLAY_ROWS, refs, REPLAY_ROWS, instances, 8},
                                     .memory = memory, .memory_bytes = sizeof memory, .scratch = scratch,
                                     .scratch_bytes = sizeof scratch, .group_bytes = KIT_GROUP_BYTES,
                                     .window_bytes = KIT_WINDOW_BYTES, .fold_only = fold_only};
    replay_config.files = simfs_port(&kit_fs);
    return evreplay_run(&replay, &replay_config, replayed);
}

static bool folded_equals(uint16_t system, const char *name, const void *wanted, uint32_t size) {
    uint32_t bytes = 0;
    const void *state = evreplay_state(&replay, system, evreplay_selector(&replay, system, name), &bytes);
    return state != NULL && bytes == size && memcmp(state, wanted, size) == 0;
}

static uint64_t file_bytes(unsigned char *into) {
    uint64_t size = 0;
    return kit_read_file(into, FILE_CAP, &size) ? size : UINT64_MAX;
}

static uint32_t newer_records(uint32_t count) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < count && index < KIT_RECORDS; index++) {
        const kit_record *record = &kit_records[index];
        bool stepped = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
        bool front = record->system == FRONT && record->kind == FLAG_RAISED;
        bool back = record->system == BACK && record->kind == BACK_FLAG;
        if (stepped && (front || back || record->system == AUDIT)) found++;
    }
    return found;
}

static uint32_t received_from(uint32_t count, uint16_t target, uint16_t kind, uint64_t seq) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < count && index < KIT_RECORDS; index++) {
        const kit_record *record = &kit_records[index];
        if (record->type != RAWFILE_RECEIVED || record->system != target || record->kind != kind) continue;
        if (record->origin.system == FRONT + 1u && record->origin.seq == seq) found++;
    }
    return found;
}

static bool delivered_once(uint32_t count, uint16_t from_kind, uint16_t target, uint16_t into_kind) {
    uint32_t events = 0;
    for (uint32_t index = 0; index < count && index < KIT_RECORDS; index++) {
        const kit_record *record = &kit_records[index];
        if (record->type != RAWFILE_EVENT || record->system != FRONT || record->kind != from_kind) continue;
        events++;
        if (received_from(count, target, into_kind, record->seq) != 1) return false;
    }
    return events > 0 && kit_count_kind(count, target, into_kind) == events;
}

static bool newer_routes_exact(void) {
    uint32_t count = kit_walk();
    if (!delivered_once(count, DESK_ORDER, AUDIT, AUDIT_ORDER) || !delivered_once(count, FLAG_RAISED, AUDIT, AUDIT_FLAG)) {
        return false;
    }
    return delivered_once(count, FLAG_RAISED, BACK, BACK_FLAG);
}

static void newer_file(ctest_t *test) {
    evhost_kit_reset();
    config = evhost_kit_config(pair_after_application());
    CHECK_EQ_I64(test, evhost_kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_kit_ask(3, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, pair_audit_state()->orders, 1);
    evhost_close(&kit_host);
}

static bool newer_kind_seen(void) {
    for (uint32_t index = 0; index < kit_outlet.count && index < KIT_SEEN; index++) {
        const kit_seen *seen = &kit_outlet.seen[index];
        if (seen->system == AUDIT || seen->kind == FLAG_RAISED || seen->kind == BACK_FLAG) return true;
    }
    return false;
}

static void t_an_older_build_opens_a_newer_file_and_skips_its_records(ctest_t *test) {
    uint32_t count;
    newer_file(test);
    count = kit_walk();
    config = evhost_kit_config(&pair_application);
    kit_clear_outlet();
    CHECK_EQ_I64(test, evhost_kit_open(&config, &report), EVHOST_OK);
    CHECK(test, newer_records(count) >= 5);
    CHECK_EQ_U64(test, report.skipped, newer_records(count));
    CHECK_EQ_U64(test, report.future_systems, 1);
    CHECK_EQ_U64(test, report.ahead_catalogs, 2);
    CHECK(test, !newer_kind_seen());
    CHECK(test, kit_states_match());
    CHECK_EQ_U64(test, pair_back_state()->orders, 1);
    CHECK_EQ_I64(test, evhost_kit_ask(5, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, pair_back_state()->orders, 2);
    CHECK(test, !newer_kind_seen());
    CHECK(test, kit_states_match());
}

static void t_the_newer_build_returns_and_delivers_the_backlog_into_its_system(ctest_t *test) {
    evreplay_report replayed;
    newer_file(test);
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_kit_ask(5, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_open_app(pair_after_application()), EVHOST_OK);
    CHECK_EQ_U64(test, evlink_pending(&kit_host.links, AUDIT), 2);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, pair_audit_state()->orders, 2);
    CHECK_EQ_U64(test, pair_audit_state()->order_sum, 8);
    CHECK(test, kit_states_match());
    CHECK(test, newer_routes_exact());
    CHECK_EQ_U64(test, evlink_pending(&kit_host.links, AUDIT), 0);
    CHECK_EQ_U64(test, evlink_pending(&kit_host.links, BACK), 0);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, replay_as(&pair_application, false, &replayed), EVREPLAY_SYSTEMS);
}

static void t_a_pending_newer_record_into_a_known_system_is_dropped(ctest_t *test) {
    uint64_t size;
    evhost_kit_reset();
    CHECK_EQ_I64(test, kit_open_app(pair_after_application()), EVHOST_OK);
    CHECK_EQ_U64(test, evlink_pending(&kit_host.links, BACK), 1);
    evhost_close(&kit_host);
    size = file_bytes(g_before);
    config = evhost_kit_config(&pair_application);
    CHECK_EQ_I64(test, evhost_kit_open(&config, &report), EVHOST_LINKS);
    CHECK_EQ_I64(test, report.links, EVLINK_DROPPED);
    CHECK_EQ_U64(test, file_bytes(g_after), size);
    CHECK_EQ_I64(test, memcmp(g_before, g_after, (size_t)size), 0);
    CHECK_EQ_I64(test, kit_open_app(pair_after_application()), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, evhost_kit_open(&config, &report), EVHOST_OK);
}

static void t_a_kind_past_the_carried_count_still_refuses(ctest_t *test) {
    uint64_t seq;
    newer_file(test);
    CHECK_EQ_I64(test, kit_open_app(pair_after_application()), EVHOST_OK);
    seq = evhost_next_seq(&kit_host, FRONT);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_craft_event(FRONT + 1, FLAG_RAISED + 1, seq, 9), RAWFILE_OK);
    config = evhost_kit_config(&pair_application);
    CHECK_EQ_I64(test, evhost_kit_open(&config, &report), EVHOST_SEQUENCE);
    CHECK_EQ_U64(test, report.system, FRONT);
    newer_file(test);
    CHECK_EQ_I64(test, kit_open_app(pair_after_application()), EVHOST_OK);
    seq = evhost_next_seq(&kit_host, FRONT);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_craft_event(FRONT + 1, FLAG_RAISED, seq + 1, 9), RAWFILE_OK);
    config = evhost_kit_config(&pair_application);
    CHECK_EQ_I64(test, evhost_kit_open(&config, &report), EVHOST_SEQUENCE);
    CHECK_EQ_U64(test, report.system, FRONT);
    newer_file(test);
    CHECK_EQ_I64(test, kit_open_app(pair_after_application()), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    seq = evhost_next_seq(&kit_host, FRONT);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_craft_event(FRONT + 1, FLAG_RAISED, seq, 9), RAWFILE_OK);
    config = evhost_kit_config(&pair_application);
    CHECK_EQ_I64(test, evhost_kit_open(&config, &report), EVHOST_LINKS);
    CHECK_EQ_I64(test, report.links, EVLINK_DROPPED);
}

static void audit_record_at(ctest_t *test, int64_t step, evhost_rc expected) {
    uint64_t seq;
    newer_file(test);
    CHECK_EQ_I64(test, kit_open_app(pair_after_application()), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    seq = evhost_next_seq(&kit_host, AUDIT);
    evhost_close(&kit_host);
    CHECK(test, seq > 1);
    CHECK_EQ_I64(test, kit_craft_event(AUDIT + 1, LOG_MARK, (uint64_t)((int64_t)seq + step), 9), RAWFILE_OK);
    config = evhost_kit_config(&pair_application);
    CHECK_EQ_I64(test, evhost_kit_open(&config, &report), expected);
    if (expected != EVHOST_OK) CHECK_EQ_U64(test, report.system, AUDIT);
}

static void t_a_gap_or_a_repeat_in_a_new_systems_skipped_records_refuses(ctest_t *test) {
    audit_record_at(test, 1, EVHOST_SEQUENCE);
    audit_record_at(test, -1, EVHOST_SEQUENCE);
    audit_record_at(test, 0, EVHOST_OK);
}

static void t_a_record_in_a_system_no_open_listed_still_refuses(ctest_t *test) {
    newer_file(test);
    CHECK_EQ_I64(test, kit_craft_event(AUDIT + 2, LOG_MARK, 1, 9), RAWFILE_OK);
    config = evhost_kit_config(&pair_application);
    CHECK_EQ_I64(test, evhost_kit_open(&config, &report), EVHOST_SYSTEMS);
    CHECK_EQ_U64(test, report.system, AUDIT + 1);
}

static void t_a_refold_after_a_refusal_skips_the_newer_records(ctest_t *test) {
    newer_file(test);
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_kit_ask(1, ACT_REFUSE), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_U64(test, pair_front_state()->refusals, 1);
    CHECK(test, kit_states_match());
}

static void t_the_newer_build_reopens_its_own_file_with_nothing_skipped(ctest_t *test) {
    newer_file(test);
    config = evhost_kit_config(pair_after_application());
    CHECK_EQ_I64(test, evhost_kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.skipped, 0);
    CHECK_EQ_U64(test, report.future_systems, 0);
    CHECK_EQ_U64(test, report.ahead_catalogs, 0);
}

static void t_a_crash_at_every_step_of_an_older_open_loses_nothing(ctest_t *test) {
    uint64_t base;
    uint64_t steps;
    newer_file(test);
    base = simfs_steps(&kit_fs);
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    steps = simfs_steps(&kit_fs) - base;
    evhost_close(&kit_host);
    for (uint64_t step = 1; step <= steps; step++) {
        newer_file(test);
        CHECK(test, simfs_fault(&kit_fs, &(simfs_fault_t){SIMFS_FAULT_CRASH, simfs_steps(&kit_fs) + step}));
        (void)kit_open_app(&pair_application);
        kit_process_died();
        CHECK(test, simfs_revive(&kit_fs));
        CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
        CHECK(test, kit_states_match());
        evhost_close(&kit_host);
        CHECK_EQ_I64(test, kit_open_app(pair_after_application()), EVHOST_OK);
        CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
        CHECK(test, kit_states_match());
        CHECK(test, newer_routes_exact());
        evhost_close(&kit_host);
    }
}

static void t_a_fold_by_an_older_build_skips_what_its_host_skips(ctest_t *test) {
    evreplay_report replayed;
    desk_tally front;
    work_sum back;
    uint32_t count;
    newer_file(test);
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_kit_ask(5, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    front = *pair_front_state();
    back = *pair_back_state();
    evhost_close(&kit_host);
    count = kit_walk();
    CHECK_EQ_I64(test, replay_as(&pair_application, true, &replayed), EVREPLAY_SAME);
    CHECK(test, newer_records(count) >= 5);
    CHECK_EQ_U64(test, replayed.skipped, newer_records(count));
    CHECK_EQ_U64(test, replayed.records, count);
    CHECK_EQ_U64(test, replayed.future_systems, 1);
    CHECK_EQ_U64(test, replayed.ahead_catalogs, 2);
    CHECK_EQ_U64(test, front.asks, 2);
    CHECK(test, folded_equals(FRONT, "desk.tally", &front, sizeof front));
    CHECK(test, folded_equals(BACK, "work.sum", &back, sizeof back));
}

static void t_a_fold_by_the_newer_build_skips_nothing(ctest_t *test) {
    evreplay_report replayed;
    newer_file(test);
    CHECK_EQ_I64(test, replay_as(pair_after_application(), true, &replayed), EVREPLAY_SAME);
    CHECK_EQ_U64(test, replayed.skipped, 0);
    CHECK_EQ_U64(test, replayed.future_systems, 0);
    CHECK_EQ_U64(test, replayed.ahead_catalogs, 0);
}

static uint64_t newer_next_seq(ctest_t *test) {
    uint64_t seq;
    newer_file(test);
    CHECK_EQ_I64(test, kit_open_app(pair_after_application()), EVHOST_OK);
    seq = evhost_next_seq(&kit_host, FRONT);
    evhost_close(&kit_host);
    return seq;
}

static void t_a_fold_refuses_what_the_host_refuses(ctest_t *test) {
    evreplay_report replayed;
    uint64_t seq = newer_next_seq(test);
    CHECK_EQ_I64(test, kit_craft_event(FRONT + 1, FLAG_RAISED + 1, seq, 9), RAWFILE_OK);
    CHECK_EQ_I64(test, replay_as(&pair_application, true, &replayed), EVREPLAY_SEQUENCE);
    seq = newer_next_seq(test);
    CHECK_EQ_I64(test, kit_craft_event(FRONT + 1, FLAG_RAISED, seq + 1, 9), RAWFILE_OK);
    CHECK_EQ_I64(test, replay_as(&pair_application, true, &replayed), EVREPLAY_SEQUENCE);
    (void)newer_next_seq(test);
    CHECK_EQ_I64(test, kit_craft_event(AUDIT + 2, LOG_MARK, 1, 9), RAWFILE_OK);
    CHECK_EQ_I64(test, replay_as(&pair_application, true, &replayed), EVREPLAY_SYSTEMS);
    seq = newer_next_seq(test);
    CHECK_EQ_I64(test, kit_craft_event(FRONT + 1, FLAG_RAISED, seq, 9), RAWFILE_OK);
    CHECK_EQ_I64(test, replay_as(&pair_application, true, &replayed), EVREPLAY_SAME);
}

static const ev_application *flag_outlet_application(void) {
    static ev_system front;
    static const ev_system *systems[3];
    static ev_application application;
    static ev_kind_ref outlets[3];
    application = *pair_after_application();
    memcpy(systems, application.systems, sizeof systems);
    front = *systems[FRONT];
    outlets[0] = front.outlets[0];
    outlets[1] = front.outlets[1];
    outlets[2] = (ev_kind_ref){FLAG_RAISED, front.subsystems[1].catalog->entries[0]};
    front.outlets = outlets;
    front.outlet_count = 3;
    systems[FRONT] = &front;
    application.systems = systems;
    application.route_count = 3;
    return &application;
}

static uint32_t flag_deliveries(uint64_t seq) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < kit_outlet.count && index < KIT_SEEN; index++) {
        const kit_seen *seen = &kit_outlet.seen[index];
        if (seen->system == FRONT && seen->kind == FLAG_RAISED && seen->seq == seq && seen->again) found++;
    }
    return found;
}

static void t_a_newer_outlet_lost_in_a_crash_is_not_sent_after_a_rollback(ctest_t *test) {
    uint64_t seq;
    evhost_kit_reset();
    kit_outlet.refuse_at = 1;
    CHECK_EQ_I64(test, kit_open_app(flag_outlet_application()), EVHOST_OUTLET);
    CHECK_EQ_U64(test, kit_outlet.seen[0].kind, FLAG_RAISED);
    seq = kit_outlet.seen[0].seq;
    kit_clear_outlet();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
    CHECK_EQ_U64(test, kit_outlet.count, 0);
    evhost_close(&kit_host);
    CHECK_EQ_I64(test, kit_open_app(flag_outlet_application()), EVHOST_OK);
    CHECK(test, kit_in_file(kit_walk(), FRONT, seq));
    CHECK_EQ_U64(test, flag_deliveries(seq), 0);
}

static void t_a_newer_outlet_lost_in_a_crash_is_sent_again_by_its_own_build(ctest_t *test) {
    uint64_t seq;
    evhost_kit_reset();
    kit_outlet.refuse_at = 1;
    CHECK_EQ_I64(test, kit_open_app(flag_outlet_application()), EVHOST_OUTLET);
    seq = kit_outlet.seen[0].seq;
    kit_clear_outlet();
    CHECK_EQ_I64(test, kit_open_app(flag_outlet_application()), EVHOST_OK);
    CHECK_EQ_U64(test, flag_deliveries(seq), 1);
}

CTEST_SUITE("evhost_forward",
            {"an_older_build_opens_a_newer_file_and_skips_its_records",
             t_an_older_build_opens_a_newer_file_and_skips_its_records},
            {"the_newer_build_returns_and_delivers_the_backlog_into_its_system",
             t_the_newer_build_returns_and_delivers_the_backlog_into_its_system},
            {"a_pending_newer_record_into_a_known_system_is_dropped",
             t_a_pending_newer_record_into_a_known_system_is_dropped},
            {"a_kind_past_the_carried_count_still_refuses", t_a_kind_past_the_carried_count_still_refuses},
            {"a_newer_outlet_lost_in_a_crash_is_not_sent_after_a_rollback",
             t_a_newer_outlet_lost_in_a_crash_is_not_sent_after_a_rollback},
            {"a_newer_outlet_lost_in_a_crash_is_sent_again_by_its_own_build",
             t_a_newer_outlet_lost_in_a_crash_is_sent_again_by_its_own_build},
            {"a_gap_or_a_repeat_in_a_new_systems_skipped_records_refuses",
             t_a_gap_or_a_repeat_in_a_new_systems_skipped_records_refuses},
            {"a_record_in_a_system_no_open_listed_still_refuses", t_a_record_in_a_system_no_open_listed_still_refuses},
            {"a_refold_after_a_refusal_skips_the_newer_records", t_a_refold_after_a_refusal_skips_the_newer_records},
            {"the_newer_build_reopens_its_own_file_with_nothing_skipped",
             t_the_newer_build_reopens_its_own_file_with_nothing_skipped},
            {"a_crash_at_every_step_of_an_older_open_loses_nothing",
             t_a_crash_at_every_step_of_an_older_open_loses_nothing},
            {"a_fold_by_an_older_build_skips_what_its_host_skips",
             t_a_fold_by_an_older_build_skips_what_its_host_skips},
            {"a_fold_by_the_newer_build_skips_nothing", t_a_fold_by_the_newer_build_skips_nothing},
            {"a_fold_refuses_what_the_host_refuses", t_a_fold_refuses_what_the_host_refuses})
