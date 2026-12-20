#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/sources_setup/tests/sources_setup_bench.h"

static sources_setup_bench src_act_bench;
static char src_act_reply[1024];
static char src_act_args[256];

static bool sources_setup_act_call(uint16_t tool, const char *args) {
    sources_setup_call_spec spec = {.caller = 1, .person = 1, .tool = tool, .args_json = args};
    return sources_setup_bench_call(&src_act_bench, &spec);
}

static void sources_setup_act_expect_str(ctest_t *test, uint16_t tool, const char *args, const char *want) {
    call_reply fixed;
    CHECK(test, sources_setup_act_call(tool, args));
    CHECK(test, sources_setup_bench_last_reply(&fixed, src_act_reply, sizeof src_act_reply));
    CHECK_EQ_STR(test, src_act_reply, want);
}

static bool sources_setup_act_seed(void) {
    if (!sources_setup_bench_open(&src_act_bench)) return false;
    if (!sources_setup_bench_seed_owner(&src_act_bench, "owner-src@example.invalid")) return false;
    return sources_setup_bench_add_person(&src_act_bench, 1, "Owner One", "owner-src@example.invalid");
}

static void t_source_settings_returns_defaults(ctest_t *test) {
    call_reply fixed;
    CHECK(test, sources_setup_act_seed());
    CHECK(test, sources_setup_act_call(2, "{}"));
    CHECK(test, sources_setup_bench_last_reply(&fixed, src_act_reply, sizeof src_act_reply));
    CHECK_EQ_U64(test, fixed.is_error, 0);
    CHECK(test, strstr(src_act_reply, "\"telegram\":{\"enabled\":1,\"period_s\":60") != NULL);
    CHECK(test, strstr(src_act_reply, "\"reviews\":{\"enabled\":1,\"period_s\":3600") != NULL);
    CHECK(test, strstr(src_act_reply, "\"hooks\":{\"enabled\":1,\"dm_window_s\":86400") != NULL);
    CHECK(test, strstr(src_act_reply, "\"submit\":{\"enabled\":1,\"rate_per_hour\":120") != NULL);
    CHECK(test, strstr(src_act_reply, "owner-src") == NULL);
}

static void t_source_set_validates_bounds_and_switches(ctest_t *test) {
    sources_settings_set tg_cfg;
    CHECK(test, sources_setup_act_seed());
    sources_setup_act_expect_str(test, 3, "{\"source\":\"telegram\",\"period_s\":9}",
                                 "Refused: period_s must be between 10 and 86400.\n");
    sources_setup_act_expect_str(test, 3,
        "{\"source\":\"telegram\",\"enabled\":false,\"period_s\":120,\"timeout_s\":5,\"limit\":10}",
        "Updated source settings.\n");
    CHECK_EQ_U64(test, sources_setup_bench_enabled_count(), 1);
    CHECK(test, !sources_setup_source_enabled(sources_setup_bench_config(), 1));
    CHECK(test, telegram_in_poll_settings(sources_setup_bench_telegram(), &tg_cfg));
    CHECK_EQ_U64(test, tg_cfg.period_s, 120);
    CHECK_EQ_U64(test, tg_cfg.timeout_s, 5);
    CHECK_EQ_U64(test, tg_cfg.limit, 10);
    sources_setup_act_expect_str(test, 3, "{\"source\":\"reviews\",\"period_s\":59}",
                                 "Refused: period_s must be between 60 and 86400.\n");
    sources_setup_act_expect_str(test, 3, "{\"source\":\"submit\",\"rate_per_hour\":257}",
                                 "Refused: rate_per_hour must be between 1 and 256.\n");
}

static void t_submit_caller_and_site_add_remove(ctest_t *test) {
    uint8_t worker_hash[SOURCES_HASH_BYTES];
    CHECK(test, sources_setup_act_seed());
    CHECK(test, submit_ask_worker_hash(7, worker_hash));
    sources_setup_act_expect_str(test, 4, "{\"source\":\"submit\",\"person\":7}", "Added submit worker.\n");
    CHECK(test, submit_ask_worker_allowed(sources_setup_bench_submit(), worker_hash));
    sources_setup_act_expect_str(test, 4, "{\"source\":\"submit\",\"site\":\"mail_one\"}", "Added submit site.\n");
    CHECK_EQ_U64(test, submit_ask_site_count(sources_setup_bench_submit()), 1);
    sources_setup_act_expect_str(test, 3, "{\"source\":\"submit\",\"enabled\":false}", "Updated source settings.\n");
    CHECK_EQ_U64(test, submit_ask_worker_count(sources_setup_bench_submit()), 0);
    sources_setup_act_expect_str(test, 3, "{\"source\":\"submit\",\"enabled\":true}", "Updated source settings.\n");
    CHECK(test, submit_ask_worker_allowed(sources_setup_bench_submit(), worker_hash));
    sources_setup_act_expect_str(test, 5, "{\"source\":\"submit\",\"person\":7}", "Removed submit worker.\n");
    CHECK(test, !submit_ask_worker_allowed(sources_setup_bench_submit(), worker_hash));
    sources_setup_act_expect_str(test, 5, "{\"source\":\"submit\",\"site\":\"mail_one\"}", "Removed submit site.\n");
    CHECK_EQ_U64(test, submit_ask_site_count(sources_setup_bench_submit()), 0);
}

static void t_hook_and_telegram_hash_callers_add_remove(ctest_t *test) {
    uint8_t acct_hash[SOURCES_HASH_BYTES];
    uint8_t chat_hash[SOURCES_HASH_BYTES];
    char hex[65];
    memset(acct_hash, 0x42, sizeof acct_hash);
    memset(chat_hash, 0x53, sizeof chat_hash);
    CHECK(test, sources_setup_act_seed());
    sources_setup_bench_hex(acct_hash, sizeof acct_hash, hex);
    snprintf(src_act_args, sizeof src_act_args, "{\"source\":\"hooks\",\"product\":1,\"account_hash\":\"%s\"}", hex);
    CHECK(test, sources_setup_act_call(4, src_act_args));
    CHECK(test, hooks_in_account_allowed(sources_setup_bench_hooks(), 1, acct_hash));
    CHECK(test, sources_setup_act_call(5, src_act_args));
    CHECK(test, !hooks_in_account_allowed(sources_setup_bench_hooks(), 1, acct_hash));
    sources_setup_bench_hex(chat_hash, sizeof chat_hash, hex);
    snprintf(src_act_args, sizeof src_act_args, "{\"source\":\"telegram\",\"chat_hash\":\"%s\"}", hex);
    CHECK(test, sources_setup_act_call(4, src_act_args));
    CHECK(test, telegram_in_chat_allowed(sources_setup_bench_telegram(), chat_hash));
    CHECK(test, sources_setup_act_call(5, src_act_args));
    CHECK(test, !telegram_in_chat_allowed(sources_setup_bench_telegram(), chat_hash));
}

static void t_sources_setup_sizes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(sources_setup_person), 160);
    CHECK_EQ_U64(test, sizeof(sources_setup_roles_book), 20760);
    CHECK_EQ_U64(test, sizeof(sources_setup_audit_row), 56);
    CHECK_EQ_U64(test, sizeof(sources_setup_audit_book), 229416);
    CHECK_EQ_U64(test, sizeof(sources_setup_config_book), 136);
    CHECK_EQ_U64(test, sizeof(sources_setup_scratch), 266240);
}

CTEST_SUITE("sources_setup_actions",
            {"source_settings_returns_defaults", t_source_settings_returns_defaults},
            {"source_set_validates_bounds_and_switches", t_source_set_validates_bounds_and_switches},
            {"submit_caller_and_site_add_remove", t_submit_caller_and_site_add_remove},
            {"hook_and_telegram_hash_callers_add_remove", t_hook_and_telegram_hash_callers_add_remove},
            {"sources_setup_sizes_pinned", t_sources_setup_sizes_pinned})
