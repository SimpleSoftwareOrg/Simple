#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhandback/tests/evhandback_kit.h"

static evhandback_ask g_asks[4];
static evhost_input g_inputs[4];
static evhandback_program g_new_prog;
static evhandback_program g_old_prog;
static evhandback_config g_config;
static const uint16_t Q_BOTH[] = {HB_KIT_Q_LAST, HB_KIT_Q_ASKS};
static const uint16_t Q_LAST[] = {HB_KIT_Q_LAST};

static void fill_inputs(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        g_asks[index].value = (uint64_t)(100u + index);
        g_inputs[index] = (evhost_input){
            .system = HB_SYSTEM, .kind = HB_ASK_KIND, .len = sizeof g_asks[index], .payload = &g_asks[index],
        };
    }
}

static void setup_pair(ctest_t *test, const ev_application *new_app, const ev_application *old_app,
                       uint32_t input_count) {
    CHECK(test, evhandback_kit_reset());
    evhandback_kit_new.application = new_app;
    evhandback_kit_old.application = old_app;
    CHECK(test, evhandback_kit_seed_source(2));
    fill_inputs(input_count);
    g_new_prog = evhandback_kit_program(&evhandback_kit_new, EV_REFUSED_BLOB_WINDOWS);
    g_old_prog = evhandback_kit_program(&evhandback_kit_old, EV_REFUSED_BLOB_WINDOWS);
    g_config = evhandback_kit_config(&g_new_prog, &g_old_prog, g_inputs, input_count);
    g_config.questions = Q_LAST;
    g_config.question_count = 1;
}

static void t_the_same_program_twice_can_go_back(ctest_t *test) {
    setup_pair(test, evhandback_app_old(), evhandback_app_old(), 2);
    g_config.questions = Q_BOTH;
    g_config.question_count = 2;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_I64(test, evhandback_kit_report.verdict, EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped, 0);
    CHECK_EQ_U64(test, evhandback_kit_new.open_calls, 1);
    CHECK_EQ_U64(test, evhandback_kit_new.close_calls, 1);
    CHECK_EQ_U64(test, evhandback_kit_old.open_calls, 1);
    CHECK_EQ_U64(test, evhandback_kit_old.close_calls, 1);
    CHECK_EQ_I64(test, evhandback_kit_old.last_skip_rule, EVHOST_SKIP_LISTED);
    CHECK_EQ_I64(test, evhandback_kit_new.last_skip_rule, EVHOST_SKIP_NONE);
}

static void t_a_new_kind_without_a_word_is_found(ctest_t *test) {
    setup_pair(test, evhandback_app_new(), evhandback_app_old(), 2);
    evhandback_app_emit_notes = 3;
    evhandback_app_emit_notes_two = 2;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CANNOT_READ);
    CHECK_EQ_I64(test, evhandback_kit_report.failed_side, EVHANDBACK_SIDE_OLD);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_OLD_OPEN);
    CHECK_EQ_I64(test, evhandback_kit_report.host_result, EVHOST_UNREAD);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped, 5);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kind_count, 2);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kinds[0].kind, HB_NOTE_KIND);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kinds[0].count, 3);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kinds[1].kind, HB_NOTE_KIND_TWO);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kinds[1].count, 2);
    CHECK_EQ_U64(test, evhandback_kit_old.close_calls, 0);
}

static void t_a_new_kind_that_is_declared_unread_passes(ctest_t *test) {
    static const evhost_skip_kind listed[] = {{HB_SYSTEM, HB_NOTE_KIND}};
    setup_pair(test, evhandback_app_new(), evhandback_app_old(), 2);
    evhandback_app_emit_notes = 4;
    g_config.skip_kinds = listed;
    g_config.skip_kind_count = 1;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped, 4);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kind_count, 1);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kinds[0].system, HB_SYSTEM);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kinds[0].kind, HB_NOTE_KIND);
    CHECK_EQ_U64(test, evhandback_kit_report.skipped_kinds[0].count, 4);
    CHECK_EQ_U64(test, evhandback_kit_old.last_skip_count, 1);
    CHECK_EQ_U64(test, evhandback_kit_old.close_calls, 1);
}

static void t_a_file_too_short_is_not_proven(ctest_t *test) {
    setup_pair(test, evhandback_app_old(), evhandback_app_old(), 2);
    g_config.min_inputs = 4;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_NOT_PROVEN);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_INPUTS);
    CHECK_EQ_U64(test, evhandback_kit_new.open_calls, 0);
    CHECK_EQ_U64(test, evhandback_kit_old.open_calls, 0);
    g_config.min_inputs = 0;
    g_config.input_count = 0;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_NOT_PROVEN);
    g_config.input_count = 2;
    g_config.min_source_records = 100;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_NOT_PROVEN);
}

static void t_a_different_answer_is_reported(ctest_t *test) {
    setup_pair(test, evhandback_app_old(), evhandback_app_old(), 2);
    evhandback_kit_old.answer_offset_enabled = true;
    evhandback_kit_old.answer_offset = 7;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_DIFFERENT);
    CHECK_EQ_I64(test, evhandback_kit_report.failed_side, EVHANDBACK_SIDE_OLD);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_OLD_LOOK);
    CHECK_EQ_U64(test, evhandback_kit_report.question, HB_KIT_Q_LAST);
    CHECK_EQ_U64(test, evhandback_kit_report.new_value, 101);
    CHECK_EQ_U64(test, evhandback_kit_report.old_value, 108);
    CHECK_EQ_U64(test, evhandback_kit_old.close_calls, 1);
}

static void t_a_failed_open_is_reported_with_host_reason(ctest_t *test) {
    setup_pair(test, evhandback_app_old(), evhandback_app_old(), 2);
    evhandback_kit_old.force_open = EVHOST_CATALOG;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CANNOT_OPEN);
    CHECK_EQ_I64(test, evhandback_kit_report.failed_side, EVHANDBACK_SIDE_OLD);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_OLD_OPEN);
    CHECK_EQ_I64(test, evhandback_kit_report.host_result, EVHOST_CATALOG);
    setup_pair(test, evhandback_app_old(), evhandback_app_old(), 2);
    evhandback_kit_new.force_open = EVHOST_LOCKED;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CANNOT_OPEN);
    CHECK_EQ_I64(test, evhandback_kit_report.failed_side, EVHANDBACK_SIDE_NEW);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_NEW_OPEN);
    CHECK_EQ_I64(test, evhandback_kit_report.host_result, EVHOST_LOCKED);
    CHECK_EQ_U64(test, evhandback_kit_old.open_calls, 0);
}

static void t_trailing_inputs_are_sent_again_to_old_program(ctest_t *test) {
    setup_pair(test, evhandback_app_old(), evhandback_app_old(), 4);
    g_config.again_count = 2;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_U64(test, evhandback_kit_new.push_calls, 4);
    CHECK_EQ_U64(test, evhandback_kit_old.push_calls, 2);
    CHECK_EQ_U64(test, evhandback_kit_old.last_pushed_values[0], 102);
    CHECK_EQ_U64(test, evhandback_kit_old.last_pushed_values[1], 103);
}

static void t_a_new_program_open_with_skip_none_runs(ctest_t *test) {
    setup_pair(test, evhandback_app_old(), evhandback_app_old(), 1);
    g_config.question_count = 0;
    g_config.questions = NULL;
    CHECK_EQ_I64(test, evhandback_check(&g_config, NULL, &evhandback_kit_report), EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_I64(test, evhandback_kit_new.last_skip_rule, EVHOST_SKIP_NONE);
    CHECK_EQ_U64(test, evhandback_kit_new.look_calls, 0);
    CHECK_EQ_U64(test, evhandback_kit_old.look_calls, 0);
}

static void t_verdict_names_match_every_enum_value(ctest_t *test) {
    CHECK_EQ_I64(test, strcmp(evhandback_verdict_name(EVHANDBACK_CAN_GO_BACK), "can go back"), 0);
    CHECK_EQ_I64(test, strcmp(evhandback_verdict_name(EVHANDBACK_NOT_PROVEN), "not proven"), 0);
    CHECK_EQ_I64(test, strcmp(evhandback_verdict_name(EVHANDBACK_CANNOT_OPEN), "cannot open"), 0);
    CHECK_EQ_I64(test, strcmp(evhandback_verdict_name(EVHANDBACK_CANNOT_READ), "cannot read"), 0);
    CHECK_EQ_I64(test, strcmp(evhandback_verdict_name(EVHANDBACK_DIFFERENT), "different"), 0);
    CHECK_EQ_I64(test, strcmp(evhandback_verdict_name(EVHANDBACK_ARG), "bad argument"), 0);
    CHECK_EQ_I64(test, strcmp(evhandback_verdict_name(EVHANDBACK_IO), "io error"), 0);
}

static void t_poison_sidecar_name_collision_is_refused(ctest_t *test) {
    setup_pair(test, evhandback_app_old(), evhandback_app_old(), 1);
    g_config.work_name = core_str_from_cstr("source.poisoned");
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_ARG);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_ARGS);
    CHECK_EQ_U64(test, evhandback_kit_old.open_calls, 0);
    g_config.work_name = evhandback_kit_work_name();
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);

    setup_pair(test, evhandback_app_old(), evhandback_app_old(), 1);
    g_config.source_name = core_str_from_cstr("work.poisoned");
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_ARG);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_ARGS);
    CHECK_EQ_U64(test, evhandback_kit_old.open_calls, 0);

    setup_pair(test, evhandback_app_old(), evhandback_app_old(), 1);
    g_config.work_name = core_str_from_cstr("source.poisonex");
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);

    setup_pair(test, evhandback_app_old(), evhandback_app_old(), 1);
    g_config.work_name = core_str_from_cstr("others.poisoned");
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);
}

static void setup_waiting(ctest_t *test, uint32_t input_count) {
    setup_pair(test, evhandback_app_old(), evhandback_app_old(), input_count);
    evhandback_kit_new.ask_may_wait = true;
    evhandback_kit_old.ask_may_wait = true;
    g_config.questions = Q_BOTH;
    g_config.question_count = 2;
}

static void check_not_run(ctest_t *test, evhandback_side side, evhandback_phase phase, uint32_t input_index) {
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_NOT_PROVEN);
    CHECK_EQ_I64(test, evhandback_kit_report.verdict, EVHANDBACK_NOT_PROVEN);
    CHECK_EQ_I64(test, evhandback_kit_report.failed_side, side);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, phase);
    CHECK_EQ_I64(test, evhandback_kit_report.host_result, EVHOST_IDLE);
    CHECK_EQ_U64(test, evhandback_kit_report.input_index, input_index);
}

static void t_a_waiting_last_input_is_run_before_the_new_answers(ctest_t *test) {
    setup_waiting(test, 1);
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_U64(test, evhandback_kit_answers.items[0].value, 100);
    CHECK_EQ_U64(test, evhandback_kit_answers.items[1].value, 3);
}

static void t_a_waiting_input_sent_again_is_run_before_the_old_answers(ctest_t *test) {
    setup_waiting(test, 2);
    g_config.again_count = 1;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_DIFFERENT);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_OLD_LOOK);
    CHECK_EQ_U64(test, evhandback_kit_report.question, HB_KIT_Q_ASKS);
    CHECK_EQ_U64(test, evhandback_kit_report.new_value, 4);
    CHECK_EQ_U64(test, evhandback_kit_report.old_value, 5);
}

static void t_an_input_the_new_program_still_holds_is_not_proven(ctest_t *test) {
    setup_waiting(test, 2);
    evhandback_kit_new.passes_idle_on = true;
    check_not_run(test, EVHANDBACK_SIDE_NEW, EVHANDBACK_PHASE_NEW_RUN, 0);
    CHECK_EQ_U64(test, evhandback_kit_new.look_calls, 0);
    CHECK_EQ_U64(test, evhandback_kit_new.close_calls, 1);
    CHECK_EQ_U64(test, evhandback_kit_old.open_calls, 0);
}

static void t_an_input_the_old_program_still_holds_is_not_proven(ctest_t *test) {
    setup_waiting(test, 2);
    g_config.again_count = 1;
    evhandback_kit_old.passes_idle_on = true;
    check_not_run(test, EVHANDBACK_SIDE_OLD, EVHANDBACK_PHASE_OLD_RUN, 1);
    CHECK_EQ_U64(test, evhandback_kit_old.look_calls, 0);
    CHECK_EQ_U64(test, evhandback_kit_old.close_calls, 1);
}

static void t_work_left_from_the_open_is_not_taken_for_the_input(ctest_t *test) {
    setup_waiting(test, 1);
    evhandback_kit_new.passes_idle_on = true;
    evhandback_kit_new.leftover_runs = 2;
    check_not_run(test, EVHANDBACK_SIDE_NEW, EVHANDBACK_PHASE_NEW_RUN, 0);
    CHECK_EQ_U64(test, evhandback_kit_new.leftover_runs, 0);
}

static void t_a_run_that_tells_no_step_is_not_proven(ctest_t *test) {
    setup_waiting(test, 1);
    evhandback_kit_new.hides_steps = true;
    check_not_run(test, EVHANDBACK_SIDE_NEW, EVHANDBACK_PHASE_NEW_RUN, 0);
}

static void t_the_old_program_ends_its_work_before_it_is_asked(ctest_t *test) {
    setup_pair(test, evhandback_app_old(), evhandback_app_old(), 1);
    evhandback_kit_old.leftover_runs = 2;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CAN_GO_BACK);
    CHECK_EQ_U64(test, evhandback_kit_old.leftover_runs, 0);
    CHECK_EQ_U64(test, evhandback_kit_old.push_calls, 0);
}

static void t_a_failed_run_before_the_first_push_is_reported(ctest_t *test) {
    setup_pair(test, evhandback_app_old(), evhandback_app_old(), 1);
    evhandback_kit_old.force_run = EVHOST_IO;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report),
                 EVHANDBACK_CANNOT_OPEN);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_OLD_RUN);
    CHECK_EQ_U64(test, evhandback_kit_report.input_index, 1);
    CHECK_EQ_U64(test, evhandback_kit_old.push_calls, 0);
}

static void t_a_search_without_an_end_fails(ctest_t *test) {
    uint32_t calls;
    setup_pair(test, evhandback_app_old(), evhandback_app_old(), 1);
    evhandback_kit_new.force_run_forever = true;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_IO);
    CHECK_EQ_I64(test, evhandback_kit_report.phase, EVHANDBACK_PHASE_NEW_RUN);
    calls = evhandback_kit_new.run_calls;
    CHECK(test, calls > EVHANDBACK_MAX_RUN_CALLS && calls < 2u * EVHANDBACK_MAX_RUN_CALLS);
}

static void t_searching_runs_are_not_counted_as_groups(ctest_t *test) {
    setup_pair(test, evhandback_app_old(), evhandback_app_old(), 1);
    evhandback_kit_new.searching_runs = EVHANDBACK_MAX_RUN_CALLS;
    evhandback_kit_new.leftover_runs = EVHANDBACK_MAX_RUN_CALLS / 2u;
    evhandback_kit_old.searching_runs = EVHANDBACK_MAX_RUN_CALLS;
    CHECK_EQ_I64(test, evhandback_check(&g_config, &evhandback_kit_answers, &evhandback_kit_report), EVHANDBACK_CAN_GO_BACK);
}

CTEST_SUITE("evhandback_verdict",
            {"the_same_program_twice_can_go_back", t_the_same_program_twice_can_go_back},
            {"a_new_kind_without_a_word_is_found", t_a_new_kind_without_a_word_is_found},
            {"a_new_kind_that_is_declared_unread_passes", t_a_new_kind_that_is_declared_unread_passes},
            {"a_file_too_short_is_not_proven", t_a_file_too_short_is_not_proven},
            {"a_different_answer_is_reported", t_a_different_answer_is_reported},
            {"a_failed_open_is_reported_with_host_reason", t_a_failed_open_is_reported_with_host_reason},
            {"trailing_inputs_are_sent_again_to_old_program", t_trailing_inputs_are_sent_again_to_old_program},
            {"a_new_program_open_with_skip_none_runs", t_a_new_program_open_with_skip_none_runs},
            {"verdict_names_match_every_enum_value", t_verdict_names_match_every_enum_value},
            {"poison_sidecar_name_collision_is_refused", t_poison_sidecar_name_collision_is_refused},
            {"a_waiting_last_input_is_run_before_the_new_answers",
             t_a_waiting_last_input_is_run_before_the_new_answers},
            {"a_waiting_input_sent_again_is_run_before_the_old_answers",
             t_a_waiting_input_sent_again_is_run_before_the_old_answers},
            {"an_input_the_new_program_still_holds_is_not_proven",
             t_an_input_the_new_program_still_holds_is_not_proven},
            {"an_input_the_old_program_still_holds_is_not_proven",
             t_an_input_the_old_program_still_holds_is_not_proven},
            {"work_left_from_the_open_is_not_taken_for_the_input",
             t_work_left_from_the_open_is_not_taken_for_the_input},
            {"a_run_that_tells_no_step_is_not_proven", t_a_run_that_tells_no_step_is_not_proven},
            {"a_failed_run_before_the_first_push_is_reported", t_a_failed_run_before_the_first_push_is_reported},
            {"the_old_program_ends_its_work_before_it_is_asked",
             t_the_old_program_ends_its_work_before_it_is_asked},
            {"a_search_without_an_end_fails", t_a_search_without_an_end_fails},
            {"searching_runs_are_not_counted_as_groups", t_searching_runs_are_not_counted_as_groups})
