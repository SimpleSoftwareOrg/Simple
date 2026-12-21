#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_setup/tests/desk_setup_bench.h"

static desk_setup_bench desk_act_bench;

static void desk_setup_act_open(ctest_t *test) {
    const char *owners[1] = {"owner@venue-example.test"};
    CHECK(test, desk_setup_bench_open(&desk_act_bench));
    CHECK_EQ_I64(test, desk_setup_bench_add_person(&desk_act_bench, 1u, "Owner", owners[0]), EVTEST_OK);
    CHECK_EQ_I64(test, desk_setup_bench_seed_owners(&desk_act_bench, owners, 1u, 100), EVTEST_OK);
}

static void desk_setup_act_fill_callers(ctest_t *test) {
    desk_ask_state *ask = desk_setup_bench_ask_state();
    for (uint32_t person = 1u; person <= 16u; person++) {
        assist_desk_caller_set item = {.person = person, .enabled = 1u};
        ev_head head = {.kind = ASSIST_DESK_CALLER_SET, .len = sizeof item, .seq = person};
        CHECK(test, desk_ask_fold(ask, &head, &item));
    }
}

static void t_desk_setup_caller_cap_site_and_lease(ctest_t *test) {
    desk_setup_act_open(test);
    CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_act_bench, &(desk_setup_bench_call){
        .tool = 4u, .caller = 1u, .person = 1u, .args = "{\"person\":77,\"enabled\":true}"}), EVTEST_OK);
    CHECK_EQ_U64(test, desk_act_bench.reply_error, 0);
    CHECK_EQ_U64(test, desk_setup_bench_count(&desk_act_bench, ASSIST_DESK_CALLER_SET), 1);
    desk_setup_act_fill_callers(test);
    CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_act_bench, &(desk_setup_bench_call){
        .tool = 4u, .caller = 1u, .person = 1u, .args = "{\"person\":99,\"enabled\":true}"}), EVTEST_OK);
    CHECK_EQ_U64(test, desk_act_bench.reply_error, 1);
    CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_act_bench, &(desk_setup_bench_call){
        .tool = 5u, .caller = 1u, .person = 1u, .args = "{\"channel\":7,\"site_id\":42,\"flags\":1}"}), EVTEST_OK);
    CHECK_EQ_U64(test, desk_act_bench.reply_error, 0);
    CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_act_bench, &(desk_setup_bench_call){
        .tool = 6u, .caller = 1u, .person = 1u, .args = "{\"lease_minutes\":121}"}), EVTEST_OK);
    CHECK_EQ_U64(test, desk_act_bench.reply_error, 1);
    CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_act_bench, &(desk_setup_bench_call){
        .tool = 6u, .caller = 1u, .person = 1u, .args = "{\"lease_minutes\":30}"}), EVTEST_OK);
    CHECK_EQ_U64(test, desk_act_bench.reply_error, 0);
}

static void t_desk_setup_playbook_and_show(ctest_t *test) {
    assist_setup_audited audit;
    desk_setup_act_open(test);
    CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_act_bench, &(desk_setup_bench_call){
        .tool = 7u, .caller = 1u, .person = 1u,
        .args = "{\"channel\":7,\"name\":\"BadName\",\"playbook_hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
                "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}"}), EVTEST_OK);
    CHECK_EQ_U64(test, desk_act_bench.reply_error, 1);
    CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_act_bench, &(desk_setup_bench_call){
        .tool = 7u, .caller = 1u, .person = 1u,
        .args = "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"00000000000000000000000000000000"
                "00000000000000000000000000000000\"}"}), EVTEST_OK);
    CHECK_EQ_U64(test, desk_act_bench.reply_error, 1);
    CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_act_bench, &(desk_setup_bench_call){
        .tool = 7u, .caller = 1u, .person = 1u,
        .args = "{\"channel\":7,\"name\":\"site_pb\",\"playbook_hash\":\"abababababababababababababababab"
                "abababababababababababababababab\"}"}), EVTEST_OK);
    CHECK_EQ_U64(test, desk_act_bench.reply_error, 0);
    CHECK(test, desk_setup_bench_audit(&desk_act_bench, &audit));
    CHECK_EQ_U64(test, audit.value_hash[0], 0xABu);
    desk_setup_bench_ask_state()->lease_minutes = 30u;
    CHECK_EQ_I64(test, desk_setup_bench_ask(&desk_act_bench, &(desk_setup_bench_call){
        .tool = 3u, .caller = 1u, .person = 1u, .args = "{}"}), EVTEST_OK);
    CHECK(test, strstr(desk_act_bench.reply_text, "lease_minutes=30") != NULL);
    CHECK(test, desk_setup_bench_records_valid(&desk_act_bench));
}

CTEST_SUITE("desk_setup_actions",
            {"caller_cap_site_and_lease", t_desk_setup_caller_cap_site_and_lease},
            {"playbook_and_show", t_desk_setup_playbook_and_show})
