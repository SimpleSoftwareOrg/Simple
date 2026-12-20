#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/submit_ask/tests/submit_ask_bench.h"

static char submit_ask_lim_args[512];
static char submit_ask_lim_batch[2560];
static char submit_ask_lim_text[260];
static char submit_ask_lim_id_hex[65];
static char submit_ask_lim_sender_hex[65];
static char submit_ask_lim_thread_hex[65];
static char submit_ask_lim_blob_hex[65];

static bool submit_ask_send_numbered(uint32_t person, int64_t now_s, uint32_t number) {
    submit_ask_bench_hex_u32(number, 0x11, submit_ask_lim_id_hex);
    submit_ask_bench_hex_u32(number, 0x22, submit_ask_lim_sender_hex);
    submit_ask_bench_hex_u32(number, 0x33, submit_ask_lim_thread_hex);
    submit_ask_bench_hex_u32(number, 0x44, submit_ask_lim_blob_hex);
    (void)snprintf(submit_ask_lim_args, sizeof submit_ask_lim_args,
                   "{\"site\":\"mail_alpha\",\"message_id\":\"%s\",\"time_utc\":1769939000,"
                   "\"sender\":\"%s\",\"thread\":\"%s\","
                   "\"text_blob\":{\"hash\":\"%s\",\"bytes\":10}}",
                   submit_ask_lim_id_hex, submit_ask_lim_sender_hex, submit_ask_lim_thread_hex,
                   submit_ask_lim_blob_hex);
    return submit_ask_bench_submit_json(person, now_s, submit_ask_lim_args);
}

static void t_limits_and_defaults_pinned_by_literal(ctest_t *test) {
    CHECK_EQ_U64(test, SUBMIT_ASK_SITES_MAX, 16);
    CHECK_EQ_U64(test, SUBMIT_ASK_WORKERS_MAX, 4);
    CHECK_EQ_U64(test, SUBMIT_ASK_DEDUP_CAP, 1024);
    CHECK_EQ_U64(test, SUBMIT_ASK_KNOWN_MAX, 32);
    CHECK_EQ_U64(test, SUBMIT_ASK_RATE_DEFAULT, 120);
    CHECK_EQ_U64(test, SUBMIT_ASK_RATE_MAX, 256);
    CHECK_EQ_U64(test, SUBMIT_ASK_RATE_WINDOW_S, 3600);
    CHECK_EQ_U64(test, SUBMIT_ASK_TEXT_BYTES_MAX, 1048576);
    CHECK_EQ_U64(test, sizeof(submit_ask_state), 41984);
    CHECK_EQ_U64(test, sizeof(submit_ask_scratch), 266240);
    CHECK(test, submit_ask_bench_open());
    CHECK_EQ_U64(test, submit_ask_rate_limit(submit_ask_bench_book()), 120);
    CHECK_EQ_U64(test, submit_ask_max_text_bytes(submit_ask_bench_book()), 1048576);
}

static void t_rate_limit_default_120_per_hour_exact_window(ctest_t *test) {
    sources_submit_answered ans;
    int64_t base = SUBMIT_ASK_BENCH_BASE_TIME_S;
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    for (uint32_t index = 0; index < 120; index++) {
        CHECK(test, submit_ask_send_numbered(SUBMIT_ASK_BENCH_WORKER_ONE, base, index));
        CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_MESSAGE_READY), 1);
    }
    CHECK(test, submit_ask_send_numbered(SUBMIT_ASK_BENCH_WORKER_ONE, base + 3599, 120));
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK(test, submit_ask_bench_read_answered(0, &ans, submit_ask_lim_text, sizeof submit_ask_lim_text));
    CHECK_EQ_U64(test, ans.reason, 2);
    CHECK_EQ_STR(test, submit_ask_lim_text, "refused: slow down.");
    CHECK(test, submit_ask_send_numbered(SUBMIT_ASK_BENCH_WORKER_ONE, base + 3600, 121));
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_MESSAGE_READY), 1);
}

static void t_dedup_ring_evicts_oldest_past_1024(ctest_t *test) {
    int64_t base = SUBMIT_ASK_BENCH_BASE_TIME_S;
    uint32_t workers[1] = {SUBMIT_ASK_BENCH_WORKER_ONE};
    const char *sites[1] = {"mail_alpha"};
    sources_submit_answered ans;
    char text[260];
    submit_ask_bench_cfg cfg = {.workers = workers, .worker_count = 1, .sites = sites, .site_count = 1,
                                .rate_per_hour = 256};
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure(&cfg));
    for (uint32_t index = 0; index < 1025; index++) {
        int64_t stamp = base + (int64_t)(index / 256U) * 4000;
        CHECK(test, submit_ask_send_numbered(SUBMIT_ASK_BENCH_WORKER_ONE, stamp, index));
    }
    CHECK_EQ_U64(test, submit_ask_dedup_count(submit_ask_bench_book()), 1024);
    CHECK(test, submit_ask_send_numbered(SUBMIT_ASK_BENCH_WORKER_ONE, base + 20000, 0));
    CHECK(test, submit_ask_bench_read_answered(0, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.outcome, 1);
    CHECK_EQ_STR(test, text, "stored");
}

static void t_oversized_blob_refused(ctest_t *test) {
    static const char over_blob[] =
        "{\"site\":\"mail_alpha\",\"message_id\":\"1111111111111111111111111111111111111111111111111111111111111111\","
        "\"time_utc\":1769939600,\"sender\":\"2222222222222222222222222222222222222222222222222222222222222222\","
        "\"thread\":\"3333333333333333333333333333333333333333333333333333333333333333\","
        "\"text_blob\":{\"hash\":\"7777777777777777777777777777777777777777777777777777777777777777\","
        "\"bytes\":1048577}}";
    sources_submit_answered ans;
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, over_blob));
    CHECK(test, submit_ask_bench_read_answered(0, &ans, submit_ask_lim_text, sizeof submit_ask_lim_text));
    CHECK_EQ_U64(test, ans.reason, 5);
    CHECK_EQ_STR(test, submit_ask_lim_text, "refused: text exceeds 1048576 bytes.");
}

static void t_batch_over_32_refused(ctest_t *test) {
    size_t pos = 0;
    sources_submit_answered ans;
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    pos += (size_t)snprintf(submit_ask_lim_batch + pos, sizeof submit_ask_lim_batch - pos,
                            "{\"site\":\"mail_alpha\",\"message_ids\":[");
    for (uint32_t index = 0; index < 33; index++) {
        submit_ask_bench_hex_u32(index, 0x77, submit_ask_lim_id_hex);
        pos += (size_t)snprintf(submit_ask_lim_batch + pos, sizeof submit_ask_lim_batch - pos,
                                "%s\"%s\"", index > 0 ? "," : "", submit_ask_lim_id_hex);
    }
    (void)snprintf(submit_ask_lim_batch + pos, sizeof submit_ask_lim_batch - pos, "]}");
    CHECK(test, submit_ask_bench_known_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S,
                                            submit_ask_lim_batch));
    CHECK(test, submit_ask_bench_read_answered(0, &ans, submit_ask_lim_text, sizeof submit_ask_lim_text));
    CHECK_EQ_U64(test, ans.reason, 9);
    CHECK_EQ_STR(test, submit_ask_lim_text, "refused: too many message ids (max 32).");
}

static void t_sixteen_sites_supported_and_unknown_refused(ctest_t *test) {
    static const uint32_t workers[1] = {SUBMIT_ASK_BENCH_WORKER_ONE};
    static const char *const sites[16] = {"s01", "s02", "s03", "s04", "s05", "s06", "s07", "s08",
                                          "s09", "s10", "s11", "s12", "s13", "s14", "s15", "s16"};
    static const char unknown[] =
        "{\"site\":\"s17\","
        "\"message_id\":\"4444444444444444444444444444444444444444444444444444444444444444\","
        "\"time_utc\":1769939600,"
        "\"sender\":\"5555555555555555555555555555555555555555555555555555555555555555\","
        "\"thread\":\"6666666666666666666666666666666666666666666666666666666666666666\","
        "\"text_blob\":{\"hash\":\"8888888888888888888888888888888888888888888888888888888888888888\","
        "\"bytes\":3}}";
    submit_ask_bench_cfg cfg = {.workers = workers, .worker_count = 1, .sites = sites, .site_count = 16};
    sources_submit_answered ans;
    char text[260];
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure(&cfg));
    CHECK_EQ_U64(test, submit_ask_site_count(submit_ask_bench_book()), 16);
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, unknown));
    CHECK(test, submit_ask_bench_read_answered(0, &ans, text, sizeof text));
    CHECK_EQ_U64(test, ans.reason, 3);
    CHECK_EQ_STR(test, text, "refused: unknown site.");
}

CTEST_SUITE("submit_ask_limits",
            {"limits_and_defaults_pinned_by_literal", t_limits_and_defaults_pinned_by_literal},
            {"rate_limit_default_120_per_hour_exact_window", t_rate_limit_default_120_per_hour_exact_window},
            {"dedup_ring_evicts_oldest_past_1024", t_dedup_ring_evicts_oldest_past_1024},
            {"oversized_blob_refused", t_oversized_blob_refused},
            {"batch_over_32_refused", t_batch_over_32_refused},
            {"sixteen_sites_supported_and_unknown_refused", t_sixteen_sites_supported_and_unknown_refused})
