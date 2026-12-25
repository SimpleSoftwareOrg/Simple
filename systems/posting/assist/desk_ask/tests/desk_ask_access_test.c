#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_ask/tests/desk_ask_bench.h"

static desk_ask_bench access_bench;

static void t_desk_ask_empty_list_refuses_all(ctest_t *test) {
    assist_desk_audited audit;
    CHECK(test, desk_ask_bench_open(&access_bench));
    for (uint16_t tool = 0; tool < 3u; tool++) {
        desk_ask_bench_call call = {.tool = tool, .caller = 4u, .person = 77u, .conn = 10u + tool, .args = "{}"};
        CHECK_EQ_I64(test, desk_ask_bench_ask(&access_bench, &call), EVTEST_OK);
        CHECK_EQ_U64(test, access_bench.reply_error, 1);
        CHECK_EQ_STR(test, access_bench.reply_text, "not_allowed");
        CHECK(test, desk_ask_bench_audit(&access_bench, &audit));
        CHECK_EQ_U64(test, audit.outcome, 2);
        CHECK_EQ_U64(test, audit.reason, 1);
        CHECK_EQ_U64(test, audit.action, tool);
    }
    CHECK_EQ_U64(test, desk_ask_audit_total(desk_ask_bench_state()), 3);
}

static void t_desk_ask_non_desk_callers_get_same_refusal(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    uint8_t pub_id[ASSIST_ID_BYTES];
    desk_ask_bench_job_spec spec = {.num = 1u, .channel = 7u, .approved = 1u, .due_utc = 1800000000,
                                    .text = "Hello venue", .playbook_byte = 0xAAu};
    CHECK(test, desk_ask_bench_open(&access_bench));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&access_bench, 77u, 1u), EVTEST_OK);
    CHECK(test, desk_ask_bench_seed_job(&spec, job_id, pub_id));
    CHECK_EQ_I64(test, desk_ask_bench_ask(&access_bench,
                                          &(desk_ask_bench_call){.tool = 0u, .caller = 4u, .person = 0u,
                                                                 .conn = 3u, .args = "{}"}), EVTEST_OK);
    CHECK_EQ_STR(test, access_bench.reply_text, "not_allowed");
    CHECK_EQ_I64(test, desk_ask_bench_ask(&access_bench,
                                          &(desk_ask_bench_call){.tool = 0u, .caller = 4u, .person = 99u,
                                                                 .conn = 4u, .args = "{}"}), EVTEST_OK);
    CHECK_EQ_STR(test, access_bench.reply_text, "not_allowed");
    CHECK_EQ_U64(test, desk_ask_bench_count(&access_bench, ASSIST_JOB_CLAIMED), 0);
}

static void t_desk_ask_every_other_class_is_refused_at_every_tool(ctest_t *test) {
    static const uint8_t others[] = {1u, 2u, 3u, 5u};
    static const uint16_t tools[] = {0u, 1u, 2u, 12u};
    assist_desk_audited audit;
    CHECK(test, desk_ask_bench_open(&access_bench));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&access_bench, 77u, 1u), EVTEST_OK);
    for (uint32_t pair = 0u; pair < 16u; pair++) {
        desk_ask_bench_call call = {.tool = tools[pair % 4u], .caller = others[pair / 4u], .person = 77u,
                                    .conn = 20u + pair, .args = "{}"};
        CHECK_EQ_I64(test, desk_ask_bench_ask(&access_bench, &call), EVTEST_OK);
        CHECK_EQ_U64(test, access_bench.reply_error, 1);
        CHECK_EQ_STR(test, access_bench.reply_text, "not_allowed");
        if (call.tool == 12u) continue;
        CHECK(test, desk_ask_bench_audit(&access_bench, &audit));
        CHECK_EQ_U64(test, audit.reason, 1);
        CHECK_EQ_U64(test, audit.caller, call.caller);
    }
}

static void t_desk_ask_revoke_and_unknown_tool_and_bad_address(ctest_t *test) {
    call_request bad_addr = {.ticket = {.conn = 9u, .person = 77u, .tool = 0u, .caller = 4u},
                             .address = {.system = 7u, .slot = 1u}, .args_bytes = 2u};
    assist_desk_audited audit;
    CHECK(test, desk_ask_bench_open(&access_bench));
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&access_bench, 77u, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, desk_ask_bench_ask(&access_bench,
                                          &(desk_ask_bench_call){.tool = 15u, .caller = 4u, .person = 77u,
                                                                 .conn = 5u, .args = "{}"}), EVTEST_OK);
    CHECK_EQ_STR(test, access_bench.reply_text, "not_allowed");
    CHECK(test, desk_ask_bench_audit(&access_bench, &audit));
    CHECK_EQ_U64(test, audit.reason, 2);
    CHECK_EQ_I64(test, desk_ask_bench_set_caller(&access_bench, 77u, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, desk_ask_caller_count(desk_ask_bench_state()), 0);
    CHECK_EQ_I64(test, desk_ask_bench_ask(&access_bench,
                                          &(desk_ask_bench_call){.tool = 0u, .caller = 4u, .person = 77u,
                                                                 .conn = 6u, .args = "{}"}), EVTEST_OK);
    CHECK_EQ_STR(test, access_bench.reply_text, "not_allowed");
    CHECK_EQ_I64(test, desk_ask_bench_ask_raw(&access_bench, &bad_addr, core_str_from_cstr("{}"),
                                              DESK_ASK_BENCH_START_UTC), EVTEST_OK);
    CHECK_EQ_U64(test, access_bench.has_reply, 0);
}

static void t_desk_ask_caller_capacity_and_audit_ring(ctest_t *test) {
    CHECK(test, desk_ask_bench_open(&access_bench));
    for (uint32_t person = 1u; person <= 17u; person++) {
        CHECK_EQ_I64(test, desk_ask_bench_set_caller(&access_bench, person, 1u), EVTEST_OK);
    }
    CHECK_EQ_U64(test, desk_ask_caller_count(desk_ask_bench_state()), 16);
    CHECK(test, desk_ask_caller_allowed(desk_ask_bench_state(), 16u));
    CHECK(test, !desk_ask_caller_allowed(desk_ask_bench_state(), 17u));
    CHECK_EQ_U64(test, desk_ask_unapplied_count(desk_ask_bench_state()), 1);
    for (uint32_t seq = 1u; seq <= 70u; seq++) {
        CHECK_EQ_I64(test, desk_ask_bench_ask(&access_bench,
                                              &(desk_ask_bench_call){.tool = 0u, .caller = 4u, .person = 17u,
                                                                     .conn = seq, .args = "{}"}), EVTEST_OK);
    }
    CHECK_EQ_U64(test, desk_ask_audit_total(desk_ask_bench_state()), 70);
    CHECK_EQ_U64(test, desk_ask_audit_last(desk_ask_bench_state())->call_conn, 70);
    CHECK(test, desk_ask_bench_records_valid(&access_bench));
}

CTEST_SUITE("desk_ask_access",
            {"empty_list_refuses_all", t_desk_ask_empty_list_refuses_all},
            {"non_desk_callers_get_same_refusal", t_desk_ask_non_desk_callers_get_same_refusal},
            {"every_other_class_is_refused_at_every_tool", t_desk_ask_every_other_class_is_refused_at_every_tool},
            {"revoke_and_unknown_tool_and_bad_address", t_desk_ask_revoke_and_unknown_tool_and_bad_address},
            {"caller_capacity_and_audit_ring", t_desk_ask_caller_capacity_and_audit_ring})
