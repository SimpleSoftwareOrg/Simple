#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_keys/tests/chan_keys_bench.h"

static chan_keys_bench gate_bench;

static void chan_keys_gate_open(ctest_t *test) {
    CHECK(test, chan_keys_bench_open(&gate_bench));
    chan_keys_bench_seed_people();
}

static void chan_keys_gate_refused(ctest_t *test, const chan_keys_bench_question *question, uint8_t reason) {
    CHECK_EQ_I64(test, chan_keys_bench_ask(&gate_bench, question), EVTEST_OK);
    CHECK_EQ_U64(test, gate_bench.replies, 1);
    CHECK_EQ_U64(test, gate_bench.is_error, 1);
    CHECK_EQ_U64(test, gate_bench.audits, 1);
    CHECK_EQ_U64(test, gate_bench.audit.outcome, 2);
    CHECK_EQ_U64(test, gate_bench.audit.reason, reason);
    CHECK(test, !chan_keys_bench_says(&gate_bench, "Telegram"));
}

static void t_chan_keys_gate_answers_each_owner_with_one_audit(ctest_t *test) {
    chan_keys_bench_question second = {.args = "{}", .person = CHAN_KEYS_BENCH_SECOND_OWNER, .tool = 4u, .caller = 1u};
    chan_keys_gate_open(test);
    CHECK_EQ_I64(test, chan_keys_bench_ask_owner(&gate_bench, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, gate_bench.replies, 1);
    CHECK_EQ_U64(test, gate_bench.audits, 1);
    CHECK_EQ_U64(test, gate_bench.audit.outcome, 1);
    CHECK_EQ_U64(test, gate_bench.audit.reason, 0);
    CHECK_EQ_U64(test, gate_bench.audit.action, 4);
    CHECK_EQ_U64(test, gate_bench.audit.setting_kind, 7);
    CHECK_EQ_U64(test, gate_bench.audit.person, 1);
    CHECK_EQ_U64(test, gate_bench.audit.call_conn, 11);
    CHECK_EQ_I64(test, chan_keys_bench_ask(&gate_bench, &second), EVTEST_OK);
    CHECK_EQ_U64(test, gate_bench.is_error, 0);
    CHECK_EQ_U64(test, gate_bench.audit.person, 3);
}

static void t_chan_keys_gate_refuses_staff(ctest_t *test) {
    chan_keys_bench_question staff = {.args = "{}", .person = CHAN_KEYS_BENCH_STAFF, .tool = 4u, .caller = 1u};
    chan_keys_gate_open(test);
    chan_keys_gate_refused(test, &staff, 2u);
}

static void t_chan_keys_gate_refuses_a_service_and_a_logged_caller(ctest_t *test) {
    chan_keys_bench_question caller = {.args = "{}", .person = CHAN_KEYS_BENCH_OWNER, .tool = 4u, .caller = 2u};
    chan_keys_gate_open(test);
    chan_keys_gate_refused(test, &caller, 1u);
    caller.caller = 3u;
    chan_keys_gate_refused(test, &caller, 1u);
}

static void t_chan_keys_gate_refuses_a_removed_owner(ctest_t *test) {
    chan_keys_bench_question owner = {.args = "{}", .person = CHAN_KEYS_BENCH_OWNER, .tool = 4u, .caller = 1u};
    chan_keys_gate_open(test);
    chan_keys_bench_remove_person(CHAN_KEYS_BENCH_OWNER);
    chan_keys_gate_refused(test, &owner, 2u);
}

static void t_chan_keys_gate_refuses_everybody_before_the_owners_are_known(ctest_t *test) {
    chan_keys_bench_question owner = {.args = "{}", .person = CHAN_KEYS_BENCH_OWNER, .tool = 4u, .caller = 1u};
    CHECK(test, chan_keys_bench_open(&gate_bench));
    chan_keys_gate_refused(test, &owner, 2u);
    chan_keys_bench_add_person(CHAN_KEYS_BENCH_OWNER, "first@club.example");
    chan_keys_gate_refused(test, &owner, 2u);
}

static void t_chan_keys_gate_leaves_the_other_tools_alone(ctest_t *test) {
    static const uint16_t others[] = {0u, 1u, 2u, 3u, 5u, 159u};
    chan_keys_gate_open(test);
    for (size_t index = 0u; index < sizeof others / sizeof others[0]; index++) {
        chan_keys_bench_question other = {.args = "{}", .person = CHAN_KEYS_BENCH_OWNER, .tool = others[index],
                                          .caller = 1u};
        CHECK_EQ_I64(test, chan_keys_bench_ask(&gate_bench, &other), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(&gate_bench.kit.bench), 0);
    }
}

static void t_chan_keys_gate_refuses_arguments_in_one_sentence(ctest_t *test) {
    static const char *const shapes[] = {"{\"channel\":1}", "{\"check\":1}", "[]", "{", "", "null"};
    chan_keys_gate_open(test);
    for (size_t index = 0u; index < sizeof shapes / sizeof shapes[0]; index++) {
        CHECK_EQ_I64(test, chan_keys_bench_ask_owner(&gate_bench, shapes[index]), EVTEST_OK);
        CHECK_EQ_U64(test, gate_bench.audits, 1);
        CHECK_EQ_U64(test, gate_bench.audit.outcome, 4);
        CHECK_EQ_U64(test, gate_bench.audit.reason, 3);
        CHECK_EQ_U64(test, gate_bench.is_error, 1);
        CHECK_EQ_STR(test, gate_bench.reply,
                     "Refused: keys takes no arguments. Never write a key in the chat. A key written in the chat is not "
                     "used and must be replaced at the provider.\n");
    }
}

static void t_chan_keys_gate_leaves_a_worker_without_an_answer(ctest_t *test) {
    chan_keys_bench_question worker = {.args = "{}", .person = CHAN_KEYS_BENCH_OWNER, .tool = 4u};
    chan_keys_gate_open(test);
    for (uint8_t caller = 4; caller <= 5; caller++) {
        worker.caller = caller;
        CHECK_EQ_I64(test, chan_keys_bench_ask(&gate_bench, &worker), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(&gate_bench.kit.bench), 0);
    }
}

CTEST_SUITE("chan_keys_gate",
            {"answers_each_owner_with_one_audit", t_chan_keys_gate_answers_each_owner_with_one_audit},
            {"refuses_staff", t_chan_keys_gate_refuses_staff},
            {"refuses_a_service_and_a_logged_caller", t_chan_keys_gate_refuses_a_service_and_a_logged_caller},
            {"refuses_a_removed_owner", t_chan_keys_gate_refuses_a_removed_owner},
            {"refuses_everybody_before_the_owners_are_known",
             t_chan_keys_gate_refuses_everybody_before_the_owners_are_known},
            {"leaves_the_other_tools_alone", t_chan_keys_gate_leaves_the_other_tools_alone},
            {"refuses_arguments_in_one_sentence", t_chan_keys_gate_refuses_arguments_in_one_sentence},
            {"leaves_a_worker_without_an_answer", t_chan_keys_gate_leaves_a_worker_without_an_answer})
