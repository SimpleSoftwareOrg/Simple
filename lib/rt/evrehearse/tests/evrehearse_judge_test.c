#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evrehearse/tests/rehearse_kit.h"

enum { STRIKING_ASKS = 4, TOTAL_AT = RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + offsetof(desk_reply, total) };

static const uint64_t striking_key = 0x5A17C3D9E1B2F3D4u;
static const int32_t striking_amount = 0x3C6B5A99;

static const evrehearse_row *row_at(uint16_t system, uint16_t kind) {
    return evrehearse_row_of(&rehearse_kit_done()->run, system, kind);
}

static bool first_added(rawfile_record *record) {
    kit_wanted wanted = {RAWFILE_RECEIVED, FRONT + 1u, FRONT_ADDED, 0};
    return kit_find_record(wanted, record);
}

static void t_the_same_code_has_no_difference(ctest_t *test) {
    const evrehearse_report *report = &rehearse_kit_done()->report;
    CHECK(test, kit_clean_file());
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app), EVREHEARSE_DONE);
    CHECK(test, report->counts.steps > 15);
    CHECK_EQ_U64(test, report->counts.same, report->counts.steps);
    CHECK_EQ_U64(test, report->counts.refused, 2);
    CHECK_EQ_U64(test, report->after_wrong, report->counts.steps);
    CHECK_EQ_U64(test, report->counts.wrong + report->counts.wanted + report->counts.unrouted, 0);
    CHECK_EQ_U64(test, rehearse_kit_done()->seen.count, 0);
    CHECK_EQ_U64(test, row_at(TALLY, COUNT_ADD)->counts.same, 7);
    CHECK_EQ_U64(test, row_at(FRONT, DESK_ASK)->counts.same, 8);
}

static void t_a_cent_is_found_at_the_first_order(ctest_t *test) {
    const evrehearse_report *report = &rehearse_kit_done()->report;
    rawfile_record added;
    CHECK(test, kit_clean_file() && first_added(&added));
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app_skewed), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, report->first_wrong.seq, added.head.seq);
    CHECK_EQ_U64(test, report->first_wrong.offset, added.offset);
    CHECK_EQ_U64(test, report->first_wrong.kind, FRONT_ADDED);
    CHECK_EQ_U64(test, report->first_wrong.system, FRONT);
    CHECK_EQ_U64(test, report->first_wrong.record, 1);
    CHECK_EQ_U64(test, report->first_wrong.byte, TOTAL_AT);
    CHECK_EQ_I64(test, report->first_wrong.why, EVREHEARSE_BYTES);
    CHECK(test, report->last_wrong.offset > added.offset);
    CHECK_EQ_U64(test, report->last_wrong.kind, FRONT_ADDED);
    CHECK_EQ_U64(test, report->after_wrong, 0);
}

static void t_an_early_difference_does_not_spread(ctest_t *test) {
    const evrehearse_report *report = &rehearse_kit_done()->report;
    CHECK(test, kit_clean_file());
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app_skewed), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, row_at(FRONT, FRONT_ADDED)->counts.wrong, 6);
    CHECK_EQ_U64(test, row_at(FRONT, FRONT_ADDED)->counts.same, 0);
    CHECK_EQ_U64(test, report->counts.wrong, 6);
    CHECK_EQ_U64(test, report->counts.same, report->counts.steps - 6);
}

static void t_a_wanted_difference_is_not_wrong(ctest_t *test) {
    const evrehearse_report *report = &rehearse_kit_done()->report;
    evrehearse_config config;
    CHECK(test, kit_clean_file());
    config = rehearse_kit_config(&replay_app_skewed);
    rehearse_kit_done()->seen.wanted_kind = FRONT_ADDED;
    CHECK_EQ_I64(test, rehearse_kit_run(&config), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, report->counts.wanted, 6);
    CHECK_EQ_U64(test, report->counts.wrong, 0);
    CHECK_EQ_U64(test, report->first_wrong.seq, 0);
    CHECK_EQ_U64(test, rehearse_kit_done()->seen.count, 6);
    CHECK_EQ_U64(test, rehearse_kit_done()->seen.stored_bytes[0], rehearse_kit_done()->seen.made_bytes[0]);
}

static void t_a_judge_is_not_needed(ctest_t *test) {
    evrehearse_config config;
    CHECK(test, kit_clean_file());
    config = rehearse_kit_config(&replay_app_skewed);
    config.judge = NULL;
    config.now_ns = NULL;
    CHECK_EQ_I64(test, rehearse_kit_run(&config), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, rehearse_kit_done()->report.counts.wrong, 6);
    CHECK_EQ_U64(test, evrehearse_time_ns(row_at(FRONT, FRONT_ADDED), 500), 0);
}

static bool quiet_file(void) {
    host_setup setup = kit_setup(&replay_app);
    bool good = replay_kit_start() && host_open(&setup) && host_run_idle();
    host_close();
    return good;
}

static void t_what_never_came_up_is_named(ctest_t *test) {
    CHECK(test, quiet_file());
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app), EVREHEARSE_DONE);
    CHECK(test, rehearse_kit_silent(FRONT, "desk.ask", NULL));
    CHECK(test, rehearse_kit_silent(FRONT, "desk.ask", "desk.clerk"));
    CHECK(test, rehearse_kit_silent(TALLY, "count.add", "count.counter"));
    CHECK(test, !rehearse_kit_silent(TALLY, "rt.started", "count.counter"));
    CHECK(test, kit_clean_file());
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app), EVREHEARSE_DONE);
    CHECK(test, !rehearse_kit_silent(FRONT, "desk.ask", NULL));
    CHECK(test, !rehearse_kit_silent(FRONT, "desk.ask", "desk.clerk"));
    CHECK(test, !rehearse_kit_silent(TALLY, "count.add", "count.counter"));
}

static bool striking_file(void) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask ask = kit_ask_of(striking_key, striking_amount, ASK_FORWARD);
    bool good = replay_kit_start() && host_open(&setup);
    for (uint32_t index = 0; good && index < STRIKING_ASKS; index++) good = host_push(&ask);
    good = good && host_run_idle();
    host_close();
    return good;
}

static void t_no_value_is_in_the_report(ctest_t *test) {
    unsigned char key[sizeof striking_key];
    unsigned char amount[sizeof striking_amount];
    memcpy(key, &striking_key, sizeof key);
    memcpy(amount, &striking_amount, sizeof amount);
    CHECK(test, striking_file());
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app_skewed), EVREHEARSE_DONE);
    CHECK(test, rehearse_kit_done()->report.counts.wrong >= STRIKING_ASKS);
    CHECK(test, !rehearse_kit_holds(key, sizeof key));
    CHECK(test, !rehearse_kit_holds(amount, sizeof amount));
}

static void t_the_time_of_a_step_is_counted(ctest_t *test) {
    evrehearse_row row = {.times = {[3] = 50, [9] = 49, [12] = 1}};
    CHECK(test, kit_clean_file());
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, evrehearse_time_ns(row_at(FRONT, DESK_ASK), 500), 1024);
    CHECK_EQ_U64(test, evrehearse_time_ns(row_at(FRONT, DESK_REPLY), 500), 0);
    CHECK_EQ_U64(test, evrehearse_time_ns(&row, 500), 16);
    CHECK_EQ_U64(test, evrehearse_time_ns(&row, 501), 1024);
    CHECK_EQ_U64(test, evrehearse_time_ns(&row, 990), 1024);
    CHECK_EQ_U64(test, evrehearse_time_ns(&row, 991), 8192);
}

CTEST_SUITE("evrehearse_judge", {"the_same_code_has_no_difference", t_the_same_code_has_no_difference},
            {"a_cent_is_found_at_the_first_order", t_a_cent_is_found_at_the_first_order},
            {"an_early_difference_does_not_spread", t_an_early_difference_does_not_spread},
            {"a_wanted_difference_is_not_wrong", t_a_wanted_difference_is_not_wrong},
            {"a_judge_is_not_needed", t_a_judge_is_not_needed},
            {"what_never_came_up_is_named", t_what_never_came_up_is_named},
            {"no_value_is_in_the_report", t_no_value_is_in_the_report},
            {"the_time_of_a_step_is_counted", t_the_time_of_a_step_is_counted})
