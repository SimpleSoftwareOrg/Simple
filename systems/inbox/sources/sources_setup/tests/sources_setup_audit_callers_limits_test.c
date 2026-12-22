#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/sources_setup/tests/sources_setup_bench.h"

typedef struct sources_setup_audit_limits_template {
    const char *head;
    const char *tail;
} sources_setup_audit_limits_template;

static sources_setup_bench sources_setup_audit_limits_bench;
static char sources_setup_audit_limits_text[1024];
static char sources_setup_audit_limits_args[256];
static char sources_setup_audit_limits_hash[65];

static const sources_setup_audit_limits_template sources_setup_audit_limits_site_template = {
    "{\"source\":\"submit\",\"site\":\"", "\"}"};
static const sources_setup_audit_limits_template sources_setup_audit_limits_hooks_template = {
    "{\"source\":\"hooks\",\"product\":1,\"account_hash\":\"", "\"}"};
static const sources_setup_audit_limits_template sources_setup_audit_limits_telegram_template = {
    "{\"source\":\"telegram\",\"chat_hash\":\"", "\"}"};
static const char *const sources_setup_audit_limits_worker_args[] = {
    "{\"source\":\"submit\",\"person\":1}", "{\"source\":\"submit\",\"person\":2}",
    "{\"source\":\"submit\",\"person\":3}", "{\"source\":\"submit\",\"person\":4}",
    "{\"source\":\"submit\",\"person\":5}"};
static const char *const sources_setup_audit_limits_sites[] = {
    "site0", "site1", "site2", "site3", "site4", "site5", "site6", "site7", "site8",
    "site9", "site10", "site11", "site12", "site13", "site14", "site15", "site16"};

static void sources_setup_audit_limits_make_hash(uint32_t index, char *out) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t position = 0; position < 64U; position++) out[position] = 'a';
    out[0] = digits[(index >> 4U) & 15U];
    out[1] = digits[index & 15U];
    out[64] = '\0';
}

static bool sources_setup_audit_limits_build(const sources_setup_audit_limits_template *tpl,
                                             const char *value, char *out, size_t cap) {
    size_t head_len = strlen(tpl->head);
    size_t value_len = strlen(value);
    size_t tail_len = strlen(tpl->tail);
    if (head_len + value_len + tail_len + 1U > cap) return false;
    memcpy(out, tpl->head, head_len);
    memcpy(out + head_len, value, value_len);
    memcpy(out + head_len + value_len, tpl->tail, tail_len);
    out[head_len + value_len + tail_len] = '\0';
    return true;
}

static bool sources_setup_audit_limits_allowed(ctest_t *test, uint16_t tool, const char *args, const char *reply) {
    call_reply fixed;
    sources_setup_viewed viewed;
    CHECK(test, sources_setup_audit_call(&sources_setup_audit_limits_bench, tool, args));
    CHECK(test, sources_setup_audit_last_reply(&sources_setup_audit_limits_bench, &fixed,
                                               sources_setup_audit_limits_text,
                                               sizeof sources_setup_audit_limits_text));
    CHECK_EQ_U64(test, fixed.is_error, 0U);
    CHECK_EQ_STR(test, sources_setup_audit_limits_text, reply);
    CHECK(test, sources_setup_audit_last_viewed(&sources_setup_audit_limits_bench, &viewed));
    CHECK_EQ_U64(test, viewed.outcome, 1U);
    CHECK_EQ_U64(test, viewed.action, (uint64_t)tool - 1U);
    CHECK_EQ_U64(test, viewed.items, 1U);
    return true;
}

static bool sources_setup_audit_limits_refused(ctest_t *test, uint16_t tool, const char *args, const char *reply) {
    sources_setup_audit_case spec = {.tool = tool, .outcome = 2U,
                                     .args = args, .reply = reply};
    return sources_setup_audit_refuse(test, &sources_setup_audit_limits_bench, &spec);
}

static void sources_setup_audit_t_submit_worker_cap(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_limits_bench));
    for (uint32_t index = 0; index < 4U; index++) {
        CHECK(test, sources_setup_audit_limits_allowed(test, 4U, sources_setup_audit_limits_worker_args[index],
                                                       "Added submit worker.\n"));
    }
    CHECK_EQ_U64(test, submit_ask_worker_count(sources_setup_bench_submit()), 4U);
    CHECK(test, sources_setup_audit_limits_allowed(test, 4U, sources_setup_audit_limits_worker_args[0],
                                                   "Added submit worker.\n"));
    CHECK(test, sources_setup_audit_limits_refused(test, 4U, sources_setup_audit_limits_worker_args[4],
                                                   "Refused: submit worker list is full (max 4).\n"));
    CHECK_EQ_U64(test, submit_ask_worker_count(sources_setup_bench_submit()), 4U);
}

static void sources_setup_audit_t_submit_site_cap(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_limits_bench));
    for (uint32_t index = 0; index < 16U; index++) {
        CHECK(test, sources_setup_audit_limits_build(&sources_setup_audit_limits_site_template,
                                                     sources_setup_audit_limits_sites[index],
                                                     sources_setup_audit_limits_args,
                                                     sizeof sources_setup_audit_limits_args));
        CHECK(test, sources_setup_audit_limits_allowed(test, 4U, sources_setup_audit_limits_args,
                                                       "Added submit site.\n"));
    }
    CHECK_EQ_U64(test, submit_ask_site_count(sources_setup_bench_submit()), 16U);
    CHECK(test, sources_setup_audit_limits_build(&sources_setup_audit_limits_site_template,
                                                 sources_setup_audit_limits_sites[16],
                                                 sources_setup_audit_limits_args,
                                                 sizeof sources_setup_audit_limits_args));
    CHECK(test, sources_setup_audit_limits_refused(test, 4U, sources_setup_audit_limits_args,
                                                   "Refused: submit site list is full (max 16).\n"));
    CHECK_EQ_U64(test, submit_ask_site_count(sources_setup_bench_submit()), 16U);
}

static void sources_setup_audit_t_hooks_pair_cap(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_limits_bench));
    for (uint32_t index = 0; index < 8U; index++) {
        sources_setup_audit_limits_make_hash(index, sources_setup_audit_limits_hash);
        CHECK(test, sources_setup_audit_limits_build(&sources_setup_audit_limits_hooks_template,
                                                     sources_setup_audit_limits_hash,
                                                     sources_setup_audit_limits_args,
                                                     sizeof sources_setup_audit_limits_args));
        CHECK(test, sources_setup_audit_limits_allowed(test, 4U, sources_setup_audit_limits_args,
                                                       "Added webhook account.\n"));
    }
    CHECK_EQ_U64(test, hooks_in_account_count(sources_setup_bench_hooks()), 8U);
    sources_setup_audit_limits_make_hash(8U, sources_setup_audit_limits_hash);
    CHECK(test, sources_setup_audit_limits_build(&sources_setup_audit_limits_hooks_template,
                                                 sources_setup_audit_limits_hash,
                                                 sources_setup_audit_limits_args,
                                                 sizeof sources_setup_audit_limits_args));
    CHECK(test, sources_setup_audit_limits_refused(test, 4U, sources_setup_audit_limits_args,
                                                   "Refused: webhook account list is full (max 8).\n"));
    CHECK_EQ_U64(test, hooks_in_account_count(sources_setup_bench_hooks()), 8U);
}

static void sources_setup_audit_t_telegram_hash_cap(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_limits_bench));
    for (uint32_t index = 0; index < 64U; index++) {
        sources_setup_audit_limits_make_hash(index, sources_setup_audit_limits_hash);
        CHECK(test, sources_setup_audit_limits_build(&sources_setup_audit_limits_telegram_template,
                                                     sources_setup_audit_limits_hash,
                                                     sources_setup_audit_limits_args,
                                                     sizeof sources_setup_audit_limits_args));
        CHECK(test, sources_setup_audit_limits_allowed(test, 4U, sources_setup_audit_limits_args,
                                                       "Added telegram chat.\n"));
    }
    CHECK_EQ_U64(test, telegram_in_allow_count(sources_setup_bench_telegram()), 64U);
    sources_setup_audit_limits_make_hash(64U, sources_setup_audit_limits_hash);
    CHECK(test, sources_setup_audit_limits_build(&sources_setup_audit_limits_telegram_template,
                                                 sources_setup_audit_limits_hash,
                                                 sources_setup_audit_limits_args,
                                                 sizeof sources_setup_audit_limits_args));
    CHECK(test, sources_setup_audit_limits_refused(test, 4U, sources_setup_audit_limits_args,
                                                   "Refused: telegram chat list is full (max 64).\n"));
    CHECK_EQ_U64(test, telegram_in_allow_count(sources_setup_bench_telegram()), 64U);
}

static void sources_setup_audit_t_submit_worker_remove_absent_accepted(ctest_t *test) {
    uint32_t rate_before;
    uint32_t text_before;
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_limits_bench));
    rate_before = submit_ask_rate_limit(sources_setup_bench_submit());
    text_before = submit_ask_max_text_bytes(sources_setup_bench_submit());
    CHECK(test, sources_setup_audit_limits_allowed(test, 5U, "{\"source\":\"submit\",\"person\":7}",
                                                   "Removed submit worker.\n"));
    CHECK_EQ_U64(test, sources_setup_audit_kind_count(&sources_setup_audit_limits_bench,
                                                      SOURCES_SUBMIT_SETTINGS), 1U);
    CHECK_EQ_U64(test, submit_ask_worker_count(sources_setup_bench_submit()), 0U);
    CHECK_EQ_U64(test, submit_ask_site_count(sources_setup_bench_submit()), 0U);
    CHECK_EQ_U64(test, submit_ask_rate_limit(sources_setup_bench_submit()), rate_before);
    CHECK_EQ_U64(test, submit_ask_max_text_bytes(sources_setup_bench_submit()), text_before);
}

static void sources_setup_audit_t_submit_site_remove_absent_accepted(ctest_t *test) {
    uint32_t rate_before;
    uint32_t text_before;
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_limits_bench));
    rate_before = submit_ask_rate_limit(sources_setup_bench_submit());
    text_before = submit_ask_max_text_bytes(sources_setup_bench_submit());
    CHECK(test, sources_setup_audit_limits_allowed(test, 5U, "{\"source\":\"submit\",\"site\":\"mail_one\"}",
                                                   "Removed submit site.\n"));
    CHECK_EQ_U64(test, sources_setup_audit_kind_count(&sources_setup_audit_limits_bench,
                                                      SOURCES_SUBMIT_SETTINGS), 1U);
    CHECK_EQ_U64(test, submit_ask_worker_count(sources_setup_bench_submit()), 0U);
    CHECK_EQ_U64(test, submit_ask_site_count(sources_setup_bench_submit()), 0U);
    CHECK_EQ_U64(test, submit_ask_rate_limit(sources_setup_bench_submit()), rate_before);
    CHECK_EQ_U64(test, submit_ask_max_text_bytes(sources_setup_bench_submit()), text_before);
}

static void sources_setup_audit_t_hooks_remove_absent_accepted(ctest_t *test) {
    uint32_t dm_before;
    uint32_t comment_before;
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_limits_bench));
    dm_before = hooks_in_dm_window_s(sources_setup_bench_hooks());
    comment_before = hooks_in_comment_window_s(sources_setup_bench_hooks());
    sources_setup_audit_limits_make_hash(0U, sources_setup_audit_limits_hash);
    CHECK(test, sources_setup_audit_limits_build(&sources_setup_audit_limits_hooks_template,
                                                 sources_setup_audit_limits_hash,
                                                 sources_setup_audit_limits_args,
                                                 sizeof sources_setup_audit_limits_args));
    CHECK(test, sources_setup_audit_limits_allowed(test, 5U, sources_setup_audit_limits_args,
                                                   "Removed webhook account.\n"));
    CHECK_EQ_U64(test, sources_setup_audit_kind_count(&sources_setup_audit_limits_bench,
                                                      SOURCES_HOOK_SETTINGS), 1U);
    CHECK_EQ_U64(test, hooks_in_account_count(sources_setup_bench_hooks()), 0U);
    CHECK_EQ_U64(test, hooks_in_dm_window_s(sources_setup_bench_hooks()), dm_before);
    CHECK_EQ_U64(test, hooks_in_comment_window_s(sources_setup_bench_hooks()), comment_before);
}

static void sources_setup_audit_t_telegram_remove_absent_accepted(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_limits_bench));
    sources_setup_audit_limits_make_hash(0U, sources_setup_audit_limits_hash);
    CHECK(test, sources_setup_audit_limits_build(&sources_setup_audit_limits_telegram_template,
                                                 sources_setup_audit_limits_hash,
                                                 sources_setup_audit_limits_args,
                                                 sizeof sources_setup_audit_limits_args));
    CHECK(test, sources_setup_audit_save(&sources_setup_audit_limits_bench));
    CHECK(test, sources_setup_audit_limits_allowed(test, 5U, sources_setup_audit_limits_args,
                                                   "Removed telegram chat.\n"));
    CHECK_EQ_U64(test, sources_setup_audit_kind_count(&sources_setup_audit_limits_bench,
                                                      SOURCES_CHAT_REMOVED), 1U);
    CHECK(test, sources_setup_audit_unchanged(&sources_setup_audit_limits_bench));
}

CTEST_SUITE("sources_setup_audit_callers_limits",
            {"submit_worker_cap_at_four_and_over_refused", sources_setup_audit_t_submit_worker_cap},
            {"submit_site_cap_at_sixteen_and_over_refused", sources_setup_audit_t_submit_site_cap},
            {"hooks_pair_cap_at_eight_and_over_refused", sources_setup_audit_t_hooks_pair_cap},
            {"telegram_hash_cap_at_64_and_over_refused", sources_setup_audit_t_telegram_hash_cap},
            {"submit_worker_remove_absent_accepted", sources_setup_audit_t_submit_worker_remove_absent_accepted},
            {"submit_site_remove_absent_accepted", sources_setup_audit_t_submit_site_remove_absent_accepted},
            {"hooks_remove_absent_accepted", sources_setup_audit_t_hooks_remove_absent_accepted},
            {"telegram_remove_absent_accepted", sources_setup_audit_t_telegram_remove_absent_accepted})
