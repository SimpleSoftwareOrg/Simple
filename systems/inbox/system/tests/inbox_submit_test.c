#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"

static inbox_bench submit_sys_bench;
static evwire_report submit_sys_report;

static bool open_submit_sys_bench(ctest_t *test) {
    if (!inbox_bench_open(&submit_sys_bench, EVWIRE_STRICT, &submit_sys_report)) return false;
    if (!inbox_bench_start(&submit_sys_bench)) return false;
    if (!inbox_bench_set_submit_settings(&submit_sys_bench, 7, "mail_sys_site")) return false;
    CHECK(test, submit_sys_bench.plan.built);
    return true;
}

static bool find_declare_row(uint16_t row_index, declare_row *out_row) {
    uint32_t offset = 0;
    rawfile_record rec;
    while (offset < submit_sys_bench.area.used &&
           rawfile_parse(submit_sys_bench.area.bytes + offset, submit_sys_bench.area.used - offset,
                         offset, &rec)) {
        if (rec.head.kind == SOURCES_DECLARE_ROW && rec.head.len >= sizeof *out_row) {
            memcpy(out_row, rec.payload, sizeof *out_row);
            if (out_row->row == row_index) return true;
        }
        offset += rec.size;
    }
    return false;
}

static void t_declare_rows_emitted_and_verdict_accepted(ctest_t *test) {
    declare_row first;
    declare_row second;
    CHECK(test, open_submit_sys_bench(test));
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&submit_sys_bench, SOURCES_DECLARE_ROW), 6);
    CHECK(test, find_declare_row(0, &first));
    CHECK(test, find_declare_row(1, &second));
    CHECK_EQ_U64(test, first.address.system, 8);
    CHECK_EQ_U64(test, first.address.slot, 2);
    CHECK_EQ_U64(test, first.row_kind, DECLARE_TOOL);
    CHECK_EQ_U64(test, second.row_kind, DECLARE_TOOL);
    inbox_bench_verdict_spec first_verdict = {.row_kind = DECLARE_TOOL, .row = 0,
                                              .verdict = ENDPOINTS_ACCEPTED, .hash = first.hash};
    inbox_bench_verdict_spec second_verdict = {.row_kind = DECLARE_TOOL, .row = 1,
                                               .verdict = ENDPOINTS_ACCEPTED, .hash = second.hash};
    CHECK(test, inbox_bench_send_verdict(&submit_sys_bench, &first_verdict));
    CHECK(test, inbox_bench_send_verdict(&submit_sys_bench, &second_verdict));
}

static void t_submit_becomes_waiting_mail_and_repeat_is_known(ctest_t *test) {
    static const char args[] =
        "{\"site\":\"mail_sys_site\","
        "\"message_id\":\"1111111111111111111111111111111111111111111111111111111111111111\","
        "\"time_utc\":1769939100,"
        "\"sender\":\"2222222222222222222222222222222222222222222222222222222222222222\","
        "\"thread\":\"3333333333333333333333333333333333333333333333333333333333333333\","
        "\"text_blob\":{\"hash\":\"abababababababababababababababababababababababababababababababab\","
        "\"bytes\":96}}";
    uint8_t want_hash[32];
    sources_submit_answered ans;
    sources_submit_seen seen;
    mail_waiting_counts waiting;
    char text[260];
    memset(want_hash, 0xAB, sizeof want_hash);
    CHECK(test, open_submit_sys_bench(test));
    CHECK(test, inbox_bench_submit_call(&submit_sys_bench, 0, 7, args));
    waiting = mail_messages_waiting(inbox_bench_mail(&submit_sys_bench), 7);
    CHECK_EQ_U64(test, waiting.new_count, 1);
    CHECK_EQ_U64(test, inbox_bench_mail(&submit_sys_bench)->messages[0].text_bytes, 96);
    CHECK_EQ_MEM(test, inbox_bench_mail(&submit_sys_bench)->messages[0].text_hash, 32, want_hash, 32);
    CHECK(test, inbox_bench_last_submit_seen(&submit_sys_bench, &seen));
    CHECK_EQ_I64(test, seen.message_utc, 1769939100);
    CHECK(test, inbox_bench_submit_call(&submit_sys_bench, 0, 7, args));
    CHECK(test, inbox_bench_last_submit_answered(&submit_sys_bench, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.outcome, 2);
    CHECK_EQ_STR(test, text, "known");
    CHECK_EQ_U64(test, inbox_bench_mail(&submit_sys_bench)->message_count, 1);
}

static void t_unlisted_caller_and_wrong_starts_rejected(ctest_t *test) {
    static const char args[] =
        "{\"site\":\"mail_sys_site\","
        "\"message_id\":\"4444444444444444444444444444444444444444444444444444444444444444\","
        "\"time_utc\":1769939100,"
        "\"sender\":\"5555555555555555555555555555555555555555555555555555555555555555\","
        "\"thread\":\"6666666666666666666666666666666666666666666666666666666666666666\","
        "\"text_blob\":{\"hash\":\"cdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcdcd\","
        "\"bytes\":12}}";
    sources_submit_answered ans;
    char text[260];
    inbox_bench_call_spec wrong = {.starts = 2, .person = 7, .tool = 0, .args_json = args};
    CHECK(test, open_submit_sys_bench(test));
    CHECK(test, inbox_bench_submit_call_spec(&submit_sys_bench, &wrong));
    CHECK_EQ_U64(test, inbox_bench_count_log_kind(&submit_sys_bench, SOURCES_CALL_ASKED), 0);
    CHECK(test, inbox_bench_submit_call(&submit_sys_bench, 0, 99, args));
    CHECK(test, inbox_bench_last_submit_answered(&submit_sys_bench, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.outcome, 4);
    CHECK_EQ_U64(test, ans.reason, 1);
    CHECK_EQ_STR(test, text, "refused: caller not permitted.");
    CHECK_EQ_U64(test, inbox_bench_mail(&submit_sys_bench)->message_count, 0);
    CHECK_EQ_U64(test, submit_ask_refused_count(inbox_bench_submit(&submit_sys_bench)), 1);
}

static void t_raw_id_refused_through_foreign_call_path(ctest_t *test) {
    static const char args[] =
        "{\"site\":\"mail_sys_site\",\"message_id\":\"raw-sys@example.invalid\",\"time_utc\":1769939100,"
        "\"sender\":\"2222222222222222222222222222222222222222222222222222222222222222\","
        "\"thread\":\"3333333333333333333333333333333333333333333333333333333333333333\","
        "\"text_blob\":{\"hash\":\"abababababababababababababababababababababababababababababababab\","
        "\"bytes\":12}}";
    sources_submit_answered ans;
    char text[260];
    CHECK(test, open_submit_sys_bench(test));
    CHECK(test, inbox_bench_submit_call(&submit_sys_bench, 0, 7, args));
    CHECK(test, inbox_bench_last_submit_answered(&submit_sys_bench, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.outcome, 4);
    CHECK_EQ_U64(test, ans.reason, 11);
    CHECK_EQ_STR(test, text, "refused: send a 64-character lowercase hex digest.");
    CHECK_EQ_U64(test, inbox_bench_mail(&submit_sys_bench)->message_count, 0);
    CHECK(test, inbox_bench_emitted_lacks(&submit_sys_bench, "raw-sys@example.invalid"));
}

static void t_known_bits_and_restart_preserve_dedup(ctest_t *test) {
    static const char msg_one[] =
        "{\"site\":\"mail_sys_site\","
        "\"message_id\":\"a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1\","
        "\"time_utc\":1769939100,"
        "\"sender\":\"b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1b1\","
        "\"thread\":\"c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1c1\","
        "\"text_blob\":{\"hash\":\"1111111111111111111111111111111111111111111111111111111111111111\","
        "\"bytes\":10}}";
    static const char query[] =
        "{\"site\":\"mail_sys_site\",\"message_ids\":["
        "\"a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1a1\","
        "\"a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2a2\"]}";
    sources_submit_answered ans;
    char text[260];
    CHECK(test, open_submit_sys_bench(test));
    CHECK(test, inbox_bench_submit_call(&submit_sys_bench, 0, 7, msg_one));
    CHECK(test, inbox_bench_submit_call(&submit_sys_bench, 1, 7, query));
    CHECK(test, inbox_bench_last_submit_answered(&submit_sys_bench, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.outcome, 3);
    CHECK_EQ_U64(test, ans.known_bits, 1);
    CHECK_EQ_STR(test, text, "10");
    CHECK(test, inbox_bench_restart(&submit_sys_bench));
    CHECK_EQ_U64(test, submit_ask_dedup_count(inbox_bench_submit(&submit_sys_bench)), 1);
    CHECK(test, inbox_bench_submit_call(&submit_sys_bench, 0, 7, msg_one));
    CHECK(test, inbox_bench_last_submit_answered(&submit_sys_bench, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.outcome, 2);
    CHECK_EQ_STR(test, text, "known");
    CHECK_EQ_U64(test, inbox_bench_mail(&submit_sys_bench)->message_count, 1);
}

CTEST_SUITE("inbox_submit",
            {"declare_rows_emitted_and_verdict_accepted",
             t_declare_rows_emitted_and_verdict_accepted},
            {"submit_becomes_waiting_mail_and_repeat_is_known",
             t_submit_becomes_waiting_mail_and_repeat_is_known},
            {"unlisted_caller_and_wrong_starts_rejected",
             t_unlisted_caller_and_wrong_starts_rejected},
            {"raw_id_refused_through_foreign_call_path",
             t_raw_id_refused_through_foreign_call_path},
            {"known_bits_and_restart_preserve_dedup",
             t_known_bits_and_restart_preserve_dedup})
