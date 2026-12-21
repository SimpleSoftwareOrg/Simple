#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"

static inbox_bench fault_bench;
static evwire_report fault_report;

static bool open_fault_bench(ctest_t *test) {
    if (!inbox_bench_open(&fault_bench, EVWIRE_STRICT, &fault_report)) return false;
    if (!inbox_bench_start(&fault_bench)) return false;
    if (!inbox_bench_add_chat(&fault_bench, 1001)) return false;
    if (!inbox_bench_set_tg_settings(&fault_bench, 60, 0, 20)) return false;
    if (!inbox_bench_set_reviews_settings(&fault_bench, 3600, 7)) return false;
    if (!inbox_bench_seed_owner(&fault_bench, "owner-fault@example.invalid")) return false;
    if (!inbox_bench_add_person(&fault_bench, 1, "Owner Fault", "owner-fault@example.invalid")) return false;
    CHECK(test, fault_bench.plan.built);
    return inbox_bench_enable_sources(&fault_bench);
}

static const inbox_bench_req *latest_req_for(const char *host) {
    for (uint32_t idx = fault_bench.request_count; idx > 0; idx--) {
        if (inbox_bench_req_host_is(&fault_bench.requests[idx - 1U], host)) {
            return &fault_bench.requests[idx - 1U];
        }
    }
    return NULL;
}

static bool answer_host(const char *host, const char *body, uint16_t status, uint32_t captured) {
    const inbox_bench_req *req = latest_req_for(host);
    uint8_t outcome = status == 0 ? TELEGRAM_IN_DRIVER_TIMEOUT : TELEGRAM_IN_DRIVER_ANSWERED;
    if (req == NULL) return false;
    inbox_bench_answer_spec spec = {.go_seq = req->fixed.go_seq, .body = body, .status = status,
                                    .captured = captured, .driver_outcome = outcome,
                                    .in_blob = (uint8_t)(captured == 0 && body != NULL ? 1 : 0),
                                    .exchanged = 1};
    return inbox_bench_answer(&fault_bench, &spec);
}

static void check_post_restart_counts(ctest_t *test) {
    CHECK_EQ_U64(test, inbox_bench_mail(&fault_bench)->message_count, 2);
    CHECK_EQ_I64(test, telegram_in_offset(inbox_bench_telegram(&fault_bench)), 51);
    CHECK(test, inbox_bench_restart(&fault_bench));
    CHECK_EQ_U64(test, inbox_bench_mail(&fault_bench)->message_count, 2);
    CHECK_EQ_I64(test, telegram_in_offset(inbox_bench_telegram(&fault_bench)), 51);
}

static void answer_both_after_restart(ctest_t *test) {
    static const char tg_body[] =
        "{\"ok\":true,\"result\":[{\"update_id\":50,\"message\":{\"message_id\":51,\"date\":1769940050,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},\"text\":\"after restart tg\"}}]}";
    static const char rev_body[] =
        "{\"reviews\":[{\"reviewId\":\"rv-restart\",\"name\":\"accounts/101/locations/202/reviews/rv-restart\","
        "\"starRating\":\"FIVE\",\"comment\":\"after restart rev\",\"updateTime\":\"2026-02-01T09:00:00Z\"}]}";
    CHECK(test, inbox_bench_tick(&fault_bench, 3600));
    CHECK(test, inbox_bench_tick(&fault_bench, 1));
    CHECK(test, answer_host("api.telegram.org", tg_body, 200, 0));
    CHECK(test, answer_host("mybusiness.googleapis.com", rev_body, 200, 0));
}

static void t_restart_mid_poll_loses_nothing_and_duplicates_nothing(ctest_t *test) {
    CHECK(test, open_fault_bench(test));
    CHECK(test, inbox_bench_tick(&fault_bench, 0));
    CHECK(test, inbox_bench_tick(&fault_bench, 1));
    CHECK_EQ_U64(test, fault_bench.request_count, 2);
    CHECK(test, inbox_bench_restart(&fault_bench));
    CHECK(test, !telegram_in_in_flight(inbox_bench_telegram(&fault_bench)));
    CHECK(test, !reviews_in_in_flight(inbox_bench_reviews(&fault_bench)));
    answer_both_after_restart(test);
    check_post_restart_counts(test);
}

static void check_reviews_keeps_polling(ctest_t *test) {
    CHECK(test, inbox_bench_tick(&fault_bench, 3600));
    CHECK(test, inbox_bench_tick(&fault_bench, 1));
    CHECK_EQ_U64(test, fault_bench.request_count, 3);
    CHECK(test, inbox_bench_req_host_is(&fault_bench.requests[2], "mybusiness.googleapis.com"));
}

static void t_refused_credential_on_telegram_keeps_reviews_polling(ctest_t *test) {
    static const char tg_401[] = "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}";
    static const char rev_body[] =
        "{\"reviews\":[{\"reviewId\":\"rv-alive\",\"name\":\"accounts/101/locations/202/reviews/rv-alive\","
        "\"starRating\":\"FOUR\",\"comment\":\"still polling\",\"updateTime\":\"2026-02-01T09:05:00Z\"}]}";
    uint8_t tg_reason = 0;
    uint8_t rev_reason = 0;
    CHECK(test, open_fault_bench(test));
    CHECK(test, inbox_bench_tick(&fault_bench, 0));
    CHECK(test, inbox_bench_tick(&fault_bench, 1));
    CHECK(test, answer_host("api.telegram.org", tg_401, 401, 0));
    CHECK(test, telegram_in_stopped(inbox_bench_telegram(&fault_bench), &tg_reason));
    CHECK_EQ_U64(test, tg_reason, 2);
    CHECK(test, !reviews_in_stopped(inbox_bench_reviews(&fault_bench), &rev_reason));
    CHECK(test, answer_host("mybusiness.googleapis.com", rev_body, 200, 0));
    CHECK_EQ_U64(test, inbox_bench_mail(&fault_bench)->message_count, 1);
    check_reviews_keeps_polling(test);
}

static void t_refused_credential_on_reviews_keeps_telegram_polling(ctest_t *test) {
    static const char err_401[] = "{\"error\":{\"code\":401}}";
    static const char tg_body[] =
        "{\"ok\":true,\"result\":[{\"update_id\":60,\"message\":{\"message_id\":61,\"date\":1769940060,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},\"text\":\"tg alive\"}}]}";
    uint8_t tg_reason = 0;
    uint8_t rev_reason = 0;
    CHECK(test, open_fault_bench(test));
    CHECK(test, inbox_bench_tick(&fault_bench, 0));
    CHECK(test, inbox_bench_tick(&fault_bench, 1));
    CHECK(test, answer_host("mybusiness.googleapis.com", err_401, 401, 0));
    CHECK(test, inbox_bench_tick(&fault_bench, 1));
    CHECK(test, answer_host("oauth2.googleapis.com", "", 400, 0));
    CHECK(test, reviews_in_stopped(inbox_bench_reviews(&fault_bench), &rev_reason));
    CHECK_EQ_U64(test, rev_reason, 2);
    CHECK(test, !telegram_in_stopped(inbox_bench_telegram(&fault_bench), &tg_reason));
    CHECK(test, answer_host("api.telegram.org", tg_body, 200, 0));
    CHECK_EQ_U64(test, inbox_bench_mail(&fault_bench)->message_count, 1);
    CHECK_EQ_I64(test, telegram_in_offset(inbox_bench_telegram(&fault_bench)), 61);
}

static void t_both_sources_due_same_tick_run_one_call_each(ctest_t *test) {
    static const char tg_body[] =
        "{\"ok\":true,\"result\":[{\"update_id\":70,\"message\":{\"message_id\":71,\"date\":1769940070,"
        "\"chat\":{\"id\":1001,\"type\":\"private\"},\"from\":{\"id\":1001},\"text\":\"concurrent tg\"}}]}";
    static const char rev_body[] =
        "{\"reviews\":[{\"reviewId\":\"rv-conc\",\"name\":\"accounts/101/locations/202/reviews/rv-conc\","
        "\"starRating\":\"FIVE\",\"comment\":\"concurrent rev\",\"updateTime\":\"2026-02-01T09:10:00Z\"}]}";
    CHECK(test, open_fault_bench(test));
    CHECK(test, inbox_bench_tick(&fault_bench, 0));
    CHECK_EQ_U64(test, inbox_bench_outcall(&fault_bench)->count, 2);
    CHECK_EQ_U64(test, fault_bench.request_count, 0);
    CHECK(test, inbox_bench_tick(&fault_bench, 1));
    CHECK_EQ_U64(test, fault_bench.request_count, 2);
    CHECK(test, inbox_bench_find_host(&fault_bench, "api.telegram.org", 0) != NULL);
    CHECK(test, inbox_bench_find_host(&fault_bench, "mybusiness.googleapis.com", 0) != NULL);
    CHECK(test, answer_host("mybusiness.googleapis.com", rev_body, 200, 0));
    CHECK(test, answer_host("api.telegram.org", tg_body, 200, 0));
    CHECK_EQ_U64(test, inbox_bench_outcall(&fault_bench)->count, 0);
    CHECK_EQ_U64(test, inbox_bench_mail(&fault_bench)->message_count, 2);
    CHECK_EQ_I64(test, telegram_in_offset(inbox_bench_telegram(&fault_bench)), 71);
}

static void t_webhook_restart_preserves_records_dedup_and_counters(ctest_t *test) {
    static const inbox_bench_hook_account hook_accounts[] = {{.product = 1, .account_id = "hook_restart_acct"}};
    static const inbox_bench_hook_cfg hook_cfg = {
        .dm_window_s = 86400, .comment_window_s = 604800, .accounts = hook_accounts, .count = 1};
    static const char dm_body[] =
        "{\"object\":\"page\",\"entry\":[{\"id\":\"hook_restart_acct\",\"time\":1769940000,"
        "\"messaging\":[{\"sender\":{\"id\":\"hook_restart_guest\"},"
        "\"recipient\":{\"id\":\"hook_restart_acct\"},\"timestamp\":1769940000000,"
        "\"message\":{\"mid\":\"hook_restart_mid\",\"text\":\"restart webhook fake\"}}]}]}";
    inbox_bench_hook_spec spec = {.body = dm_body, .product = 1, .store_blob = 1};
    sources_hook_ended ended;
    CHECK(test, open_fault_bench(test));
    CHECK(test, inbox_bench_set_hook_settings(&fault_bench, &hook_cfg));
    CHECK(test, inbox_bench_deliver_hook(&fault_bench, &spec));
    CHECK_EQ_U64(test, inbox_bench_mail(&fault_bench)->message_count, 1);
    CHECK_EQ_U64(test, hooks_in_dedup_count(inbox_bench_hooks(&fault_bench)), 1);
    CHECK(test, inbox_bench_restart(&fault_bench));
    CHECK_EQ_U64(test, inbox_bench_mail(&fault_bench)->message_count, 1);
    CHECK_EQ_U64(test, hooks_in_dedup_count(inbox_bench_hooks(&fault_bench)), 1);
    CHECK_EQ_U64(test, hooks_in_counters_of(inbox_bench_hooks(&fault_bench)).accepted, 1);
    CHECK(test, inbox_bench_deliver_hook(&fault_bench, &spec));
    CHECK(test, inbox_bench_last_hook_ended(&fault_bench, &ended));
    CHECK_EQ_U64(test, ended.accepted, 0);
    CHECK_EQ_U64(test, ended.duplicate, 1);
    CHECK_EQ_U64(test, inbox_bench_mail(&fault_bench)->message_count, 1);
}

CTEST_SUITE("inbox_fault",
            {"restart_mid_poll_loses_nothing_and_duplicates_nothing",
             t_restart_mid_poll_loses_nothing_and_duplicates_nothing},
            {"refused_credential_on_telegram_keeps_reviews_polling",
             t_refused_credential_on_telegram_keeps_reviews_polling},
            {"refused_credential_on_reviews_keeps_telegram_polling",
             t_refused_credential_on_reviews_keeps_telegram_polling},
            {"both_sources_due_same_tick_run_one_call_each",
             t_both_sources_due_same_tick_run_one_call_each},
            {"webhook_restart_preserves_records_dedup_and_counters",
             t_webhook_restart_preserves_records_dedup_and_counters})
