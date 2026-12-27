#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evrehearse/tests/rehearse_kit.h"

enum { OLD = 7, NEWER = 9, IMPORTED = 2 };

static const evrehearse_report *report_of(void) {
    return &rehearse_kit_done()->report;
}

static void t_a_version_in_the_head_is_no_difference(ctest_t *test) {
    static const uint16_t versions[] = {OLD};
    CHECK(test, kit_clean_file() && replay_kit_put_versions(versions, 1));
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, report_of()->counts.same, report_of()->counts.steps);
    CHECK_EQ_U64(test, report_of()->counts.other_version, 0);
}

static void t_steps_of_another_version_are_only_counted(ctest_t *test) {
    static const uint16_t versions[] = {OLD};
    evrehearse_config config;
    uint64_t steps;
    CHECK(test, kit_clean_file() && replay_kit_put_versions(versions, 1));
    config = rehearse_kit_config(&replay_app_skewed);
    config.old_version = OLD;
    CHECK_EQ_I64(test, rehearse_kit_run(&config), EVREHEARSE_DONE);
    steps = report_of()->counts.steps;
    CHECK_EQ_U64(test, report_of()->counts.wrong, 6);
    config = rehearse_kit_config(&replay_app_skewed);
    config.old_version = NEWER;
    CHECK_EQ_I64(test, rehearse_kit_run(&config), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, report_of()->counts.steps, 0);
    CHECK_EQ_U64(test, report_of()->counts.wrong, 0);
    CHECK_EQ_U64(test, report_of()->counts.other_version, steps);
}

static void t_a_removed_route_is_counted_and_folded(ctest_t *test) {
    kit_model model;
    uint32_t bytes = 0;
    CHECK(test, kit_clean_file() && kit_model_fold(&model));
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app_unmarked), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, report_of()->counts.unrouted, model.book.marks);
    CHECK(test, model.book.marks > 0);
    CHECK_EQ_U64(test, report_of()->counts.same, report_of()->counts.steps);
    CHECK(test, memcmp(evdry_state(rehearse_kit_done()->run.config.systems[FRONT], 0, &bytes), &model.book, sizeof model.book) == 0);
}

static void t_a_blob_and_a_refusal_there_are_the_same(ctest_t *test) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask blob = kit_blob_ask(5);
    kit_ask refused = kit_ask_of(6, 1, ASK_REFUSE_THERE);
    setup.blobs = kit_blob_window;
    setup.blob_context = kit_blob_bytes();
    CHECK(test, replay_kit_start() && host_open(&setup) && host_push(&blob) && host_push(&refused) && host_run_idle());
    host_close();
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, report_of()->counts.refused, 1);
    CHECK_EQ_U64(test, report_of()->counts.same, report_of()->counts.steps);
}

static bool import_file(bool ended) {
    desk_ask ask = {1, 50, ASK_FORWARD, 0};
    desk_reply reply = {1, 999999};
    bool good = replay_kit_start() && conv_create();
    good = good && conv_event(FRONT, DESK_ASK, 0, kit_bytes(&ask, sizeof ask));
    good = good && conv_event(FRONT, DESK_REPLY, 77, kit_bytes(&reply, sizeof reply)) && conv_commit();
    good = good && (!ended || conv_end_import(2));
    conv_close();
    return good;
}

static void t_imported_records_are_folded_only(ctest_t *test) {
    host_setup setup = kit_setup(&replay_app);
    kit_ask ask = kit_ask_of(31, 5, ASK_FORWARD);
    CHECK(test, import_file(true) && host_open(&setup) && host_push(&ask) && host_run_idle());
    host_close();
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app), EVREHEARSE_DONE);
    CHECK_EQ_U64(test, report_of()->imported, IMPORTED);
    CHECK(test, report_of()->counts.steps > 3);
    CHECK_EQ_U64(test, report_of()->counts.same, report_of()->counts.steps);
    CHECK(test, import_file(true));
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app), EVREHEARSE_DONE);
    CHECK(test, !rehearse_kit_silent(FRONT, "desk.ask", NULL));
    CHECK(test, rehearse_kit_silent(FRONT, "desk.ask", "desk.clerk"));
    CHECK(test, import_file(false));
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app), EVREHEARSE_IMPORT);
}

static void t_a_changed_file_stops_the_walk(ctest_t *test) {
    rawfile_record record;
    CHECK(test, kit_clean_file() && kit_find_record((kit_wanted){RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 1}, &record));
    CHECK(test, kit_raw_change(record.offset + RAWFILE_EVENT_HEAD_AT, 1));
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app), EVREHEARSE_CORRUPT);
    CHECK(test, kit_clean_file() && kit_seal_change(record.offset + RAWFILE_EVENT_HEAD_AT + offsetof(ev_head, seq), 0x40));
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app), EVREHEARSE_TAKE);
    CHECK_EQ_I64(test, report_of()->dry, EVDRY_SEQUENCE);
    CHECK_EQ_U64(test, report_of()->stopped_at.offset, record.offset);
}

static void t_a_step_that_makes_fewer_or_more_is_found(ctest_t *test) {
    rawfile_record reply;
    rawfile_record ask;
    CHECK(test, kit_clean_file() && kit_find_record((kit_wanted){RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 0}, &ask));
    CHECK(test, kit_seal_change(ask.offset + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + offsetof(desk_ask, mode), ASK_REFUSE));
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app), EVREHEARSE_DONE);
    CHECK_EQ_I64(test, report_of()->first_wrong.why, EVREHEARSE_REFUSES);
    CHECK_EQ_U64(test, report_of()->first_wrong.offset, ask.offset);
    CHECK(test, kit_clean_file() && kit_find_record((kit_wanted){RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 2}, &reply));
    CHECK(test, kit_seal_change(reply.offset + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + offsetof(desk_ask, mode), ASK_REFUSE));
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app), EVREHEARSE_DONE);
    CHECK_EQ_I64(test, report_of()->first_wrong.why, EVREHEARSE_TAKES);
    CHECK_EQ_U64(test, report_of()->first_wrong.offset, reply.offset);
}

static void t_a_value_outside_its_limits_is_no_input(ctest_t *test) {
    rawfile_record ask;
    CHECK(test, kit_clean_file() && kit_find_record((kit_wanted){RAWFILE_EVENT, FRONT + 1u, DESK_ASK, 0}, &ask));
    CHECK(test, kit_seal_change(ask.offset + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + offsetof(desk_ask, mode), 8));
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app), EVREHEARSE_DONE);
    CHECK_EQ_I64(test, report_of()->first_wrong.why, EVREHEARSE_NO_INPUT);
    CHECK_EQ_U64(test, report_of()->first_wrong.offset, ask.offset);
}

static uint64_t commit_behind(uint64_t offset) {
    rawfile_record record;
    uint64_t count = 0;
    for (uint32_t index = 0; kit_record_at(UINT64_MAX, index, &record, &count); index++) {
        if (record.offset > offset && record.type == RAWFILE_COMMIT) return record.offset + record.size;
    }
    return 0;
}

static uint64_t steps_before(uint64_t offset) {
    rawfile_record record;
    uint64_t count = 0;
    uint64_t steps = 0;
    for (uint32_t index = 0; kit_record_at(UINT64_MAX, index, &record, &count) && record.offset < offset; index++) {
        if (record.type == RAWFILE_RECEIVED || (record.type == RAWFILE_EVENT && record.head.cause == 0)) steps++;
    }
    return steps;
}

static void t_the_last_whole_step_before_a_fault_counts(ctest_t *test) {
    rawfile_record added;
    uint64_t next;
    uint64_t steps;
    CHECK(test, kit_clean_file() && kit_find_record((kit_wanted){RAWFILE_RECEIVED, FRONT + 1u, FRONT_ADDED, 0}, &added));
    next = commit_behind(added.offset);
    steps = steps_before(next);
    CHECK(test, next != 0 && kit_raw_change(next + RAWFILE_EVENT_HEAD_AT, 1));
    CHECK_EQ_I64(test, rehearse_kit_app(&replay_app_skewed), EVREHEARSE_CORRUPT);
    CHECK_EQ_U64(test, report_of()->counts.steps, steps);
    CHECK_EQ_U64(test, report_of()->counts.wrong, 1);
    CHECK_EQ_U64(test, report_of()->first_wrong.offset, added.offset);
    CHECK_EQ_U64(test, report_of()->stopped_at.offset, 0);
}

static void t_wrong_arguments_are_refused(ctest_t *test) {
    evrehearse_config config;
    evrehearse_silent silent;
    CHECK(test, kit_clean_file());
    config = rehearse_kit_config(&replay_app);
    config.memory_bytes = evrehearse_memory_bytes(KIT_GROUP_BYTES) - 1u;
    CHECK_EQ_I64(test, rehearse_kit_run(&config), EVREHEARSE_MEMORY);
    config = rehearse_kit_config(&replay_app);
    config.memory_bytes = evrehearse_memory_bytes(KIT_GROUP_BYTES);
    CHECK_EQ_I64(test, rehearse_kit_run(&config), EVREHEARSE_DONE);
    config.row_cap = evrehearse_row_count(config.systems, 2) - 1u;
    CHECK_EQ_I64(test, rehearse_kit_run(&config), EVREHEARSE_MEMORY);
    CHECK(test, !evrehearse_never(&rehearse_kit_done()->run, 0, &silent));
    config.row_cap++;
    CHECK_EQ_I64(test, rehearse_kit_run(&config), EVREHEARSE_DONE);
    CHECK_EQ_I64(test, evrehearse_run(&rehearse_kit_done()->run, &config, &rehearse_kit_done()->report), EVREHEARSE_ARG);
    config = rehearse_kit_config(&replay_app);
    config.memory += 4;
    CHECK_EQ_I64(test, rehearse_kit_run(&config), EVREHEARSE_ARG);
    CHECK_EQ_U64(test, report_of()->records, 0);
    config.group_bytes = RAWFILE_MIN_GROUP_BYTES - 1u;
    CHECK_EQ_I64(test, rehearse_kit_run(&config), EVREHEARSE_ARG);
}

CTEST_SUITE("evrehearse_walk", {"a_version_in_the_head_is_no_difference", t_a_version_in_the_head_is_no_difference},
            {"steps_of_another_version_are_only_counted", t_steps_of_another_version_are_only_counted},
            {"a_removed_route_is_counted_and_folded", t_a_removed_route_is_counted_and_folded},
            {"a_blob_and_a_refusal_there_are_the_same", t_a_blob_and_a_refusal_there_are_the_same},
            {"imported_records_are_folded_only", t_imported_records_are_folded_only},
            {"a_changed_file_stops_the_walk", t_a_changed_file_stops_the_walk},
            {"a_step_that_refuses_or_takes_is_found", t_a_step_that_makes_fewer_or_more_is_found},
            {"a_value_outside_its_limits_is_no_input", t_a_value_outside_its_limits_is_no_input},
            {"the_last_whole_step_before_a_fault_counts", t_the_last_whole_step_before_a_fault_counts},
            {"wrong_arguments_are_refused", t_wrong_arguments_are_refused})
