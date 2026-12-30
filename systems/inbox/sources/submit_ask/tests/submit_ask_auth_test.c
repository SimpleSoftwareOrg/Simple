#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/submit_ask/tests/submit_ask_bench.h"

static void submit_ask_check_caller_refused(ctest_t *test) {
    sources_submit_answered ans;
    call_reply reply;
    sources_submit_refused ref;
    char text[260];
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_SUBMIT_REFUSED), 1);
    CHECK(test, submit_ask_bench_read_refused(0, &ref));
    CHECK_EQ_U64(test, ref.reason, 1);
    CHECK(test, submit_ask_bench_read_answered(0, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.outcome, 4);
    CHECK_EQ_U64(test, ans.reason, 1);
    CHECK_EQ_STR(test, text, "refused: caller not permitted.");
    CHECK(test, submit_ask_bench_read_reply(0, &reply, text, sizeof text));
    CHECK_EQ_U64(test, reply.is_error, 1);
    CHECK_EQ_STR(test, text, "refused: caller not permitted.");
}

static void t_empty_worker_list_fails_closed(ctest_t *test) {
    static const char args[] = "{\"site\":\"mail_alpha\"}";
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, args));
    submit_ask_check_caller_refused(test);
    CHECK_EQ_U64(test, submit_ask_refused_count(submit_ask_bench_book()), 1);
}

static void t_person_and_logged_classes_are_refused(ctest_t *test) {
    static const char args[] = "{\"site\":\"mail_alpha\"}";
    submit_ask_bench_call spec = {.conn = 1, .person = SUBMIT_ASK_BENCH_WORKER_ONE,
                                  .tool = SUBMIT_ASK_TOOL_SUBMIT, .caller = CALL_CALLER_PERSON,
                                  .time_us = (int64_t)SUBMIT_ASK_BENCH_BASE_TIME_S * 1000000,
                                  .args_json = args};
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_send(&spec));
    submit_ask_check_caller_refused(test);
    spec.caller = CALL_CALLER_LOGGED;
    CHECK(test, submit_ask_bench_send(&spec));
    submit_ask_check_caller_refused(test);
    CHECK_EQ_U64(test, submit_ask_refused_reason_count(submit_ask_bench_book(), 1), 2);
}

static void t_unlisted_reader_and_zero_person_refused_with_same_text(ctest_t *test) {
    static const char bad_site[] = "{\"site\":\"no_such_site\"}";
    static const char broken_json[] = "{not-json";
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_INTRUDER, SUBMIT_ASK_BENCH_BASE_TIME_S, bad_site));
    submit_ask_check_caller_refused(test);
    CHECK(test, submit_ask_bench_submit_json(0, SUBMIT_ASK_BENCH_BASE_TIME_S, broken_json));
    submit_ask_check_caller_refused(test);
    CHECK(test, submit_ask_bench_known_json(SUBMIT_ASK_BENCH_INTRUDER, SUBMIT_ASK_BENCH_BASE_TIME_S, bad_site));
    submit_ask_check_caller_refused(test);
    CHECK_EQ_U64(test, submit_ask_refused_count(submit_ask_bench_book()), 3);
}

static void t_bad_address_and_ticket_dropped_silently(ctest_t *test) {
    call_request req = {.ticket = {.conn = 1, .person = SUBMIT_ASK_BENCH_WORKER_ONE,
                                   .tool = 0, .caller = CALL_CALLER_INBOX},
                        .starts = 1, .address = {.system = 1, .slot = 2}, .args_bytes = 2};
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_call_raw(&req, "{}", 2, (int64_t)SUBMIT_ASK_BENCH_BASE_TIME_S * 1000000));
    CHECK_EQ_U64(test, submit_ask_bench_outputs(), 0);
    req.address.system = 8;
    req.address.slot = 1;
    CHECK(test, submit_ask_bench_call_raw(&req, "{}", 2, (int64_t)SUBMIT_ASK_BENCH_BASE_TIME_S * 1000000));
    CHECK_EQ_U64(test, submit_ask_bench_outputs(), 0);
    req.address.slot = 2;
    req.ticket.reserved = 1;
    CHECK(test, !submit_ask_bench_call_raw(&req, "{}", 2, (int64_t)SUBMIT_ASK_BENCH_BASE_TIME_S * 1000000));
    CHECK_EQ_U64(test, submit_ask_bench_outputs(), 0);
}

static void t_other_service_classes_are_refused(ctest_t *test) {
    submit_ask_bench_call spec = {.conn = 1, .person = SUBMIT_ASK_BENCH_WORKER_ONE,
                                  .tool = SUBMIT_ASK_TOOL_SUBMIT,
                                  .time_us = (int64_t)SUBMIT_ASK_BENCH_BASE_TIME_S * 1000000,
                                  .args_json = "{\"site\":\"mail_alpha\"}"};
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    spec.caller = CALL_CALLER_READER;
    CHECK(test, submit_ask_bench_send(&spec));
    submit_ask_check_caller_refused(test);
    spec.caller = CALL_CALLER_DESK;
    CHECK(test, submit_ask_bench_send(&spec));
    submit_ask_check_caller_refused(test);
    CHECK_EQ_U64(test, submit_ask_refused_reason_count(submit_ask_bench_book(), 1), 2);
}

static void t_four_worker_allowlist_accepts_listed_only(ctest_t *test) {
    static const uint32_t workers[4] = {10, 20, 30, 40};
    static const char *const sites[1] = {"mail_alpha"};
    static const char args[] =
        "{\"site\":\"mail_alpha\","
        "\"message_id\":\"1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a\","
        "\"time_utc\":1769939600,"
        "\"sender\":\"2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b2b\","
        "\"thread\":\"3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c3c\","
        "\"text_blob\":{\"hash\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\","
        "\"bytes\":4}}";
    submit_ask_bench_cfg cfg = {.workers = workers, .worker_count = 4, .sites = sites, .site_count = 1};
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure(&cfg));
    CHECK_EQ_U64(test, submit_ask_worker_count(submit_ask_bench_book()), 4);
    CHECK(test, submit_ask_bench_submit_json(40, SUBMIT_ASK_BENCH_BASE_TIME_S, args));
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_MESSAGE_READY), 1);
    CHECK(test, submit_ask_bench_submit_json(41, SUBMIT_ASK_BENCH_BASE_TIME_S, args));
    submit_ask_check_caller_refused(test);
}

CTEST_SUITE("submit_ask_auth",
            {"empty_worker_list_fails_closed", t_empty_worker_list_fails_closed},
            {"person_and_logged_classes_are_refused", t_person_and_logged_classes_are_refused},
            {"unlisted_reader_and_zero_person_refused_with_same_text",
             t_unlisted_reader_and_zero_person_refused_with_same_text},
            {"bad_address_and_ticket_dropped_silently", t_bad_address_and_ticket_dropped_silently},
            {"other_service_classes_are_refused", t_other_service_classes_are_refused},
            {"four_worker_allowlist_accepts_listed_only", t_four_worker_allowlist_accepts_listed_only})
