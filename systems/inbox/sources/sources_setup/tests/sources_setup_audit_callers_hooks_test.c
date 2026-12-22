#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/sources_setup/tests/sources_setup_bench.h"

typedef struct sources_setup_audit_hooks_row {
    const char *args;
    const char *reply;
    uint8_t outcome;
    uint8_t reserved[7];
} sources_setup_audit_hooks_row;

typedef struct sources_setup_audit_hooks_template {
    const char *head;
    const char *tail;
    const char *reply;
} sources_setup_audit_hooks_template;

static sources_setup_bench sources_setup_audit_hooks_bench;
static char sources_setup_audit_hooks_text[1024];
static char sources_setup_audit_hooks_args[256];

static const sources_setup_audit_hooks_template sources_setup_audit_hooks_template_value = {
    "{\"source\":\"hooks\",\"product\":1,\"account_hash\":\"", "\"}",
    "Refused: account_hash must be 64 lowercase hex digits.\n"};
static const char sources_setup_audit_hooks_hash_63[] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcde";
static const char sources_setup_audit_hooks_hash_65[] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0";
static const char sources_setup_audit_hooks_hash_upper[] =
    "0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF";
static const char sources_setup_audit_hooks_hash_nonhex[] =
    "g123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
static const char sources_setup_audit_hooks_hash_zero[] =
    "0000000000000000000000000000000000000000000000000000000000000000";
static const char sources_setup_audit_hooks_args_one[] =
    "{\"source\":\"hooks\",\"product\":1,\"account_hash\":\""
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\"}";
static const char sources_setup_audit_hooks_args_two[] =
    "{\"source\":\"hooks\",\"product\":2,\"account_hash\":\""
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\"}";

static bool sources_setup_audit_hooks_build(const sources_setup_audit_hooks_template *tpl,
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

static bool sources_setup_audit_hooks_row_apply(ctest_t *test, const sources_setup_audit_hooks_row *row,
                                                uint16_t tool) {
    sources_setup_audit_case spec = {.tool = tool, .outcome = row->outcome, .args = row->args,
                                     .reply = row->reply};
    return sources_setup_audit_refuse(test, &sources_setup_audit_hooks_bench, &spec);
}

static bool sources_setup_audit_hooks_hash_refused(ctest_t *test, const char *hash) {
    sources_setup_audit_case spec = {.tool = 4U, .outcome = 4U,
                                     .args = sources_setup_audit_hooks_args,
                                     .reply = sources_setup_audit_hooks_template_value.reply};
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        spec.tool = tool;
        if (!sources_setup_audit_hooks_build(&sources_setup_audit_hooks_template_value, hash,
                                             sources_setup_audit_hooks_args,
                                             sizeof sources_setup_audit_hooks_args)) return false;
        if (!sources_setup_audit_refuse(test, &sources_setup_audit_hooks_bench, &spec)) return false;
    }
    return true;
}

static bool sources_setup_audit_hooks_allowed(ctest_t *test, const char *args, const char *reply) {
    call_reply fixed;
    sources_setup_viewed viewed;
    CHECK(test, sources_setup_audit_call(&sources_setup_audit_hooks_bench, 4U, args));
    CHECK(test, sources_setup_audit_last_reply(&sources_setup_audit_hooks_bench, &fixed,
                                               sources_setup_audit_hooks_text,
                                               sizeof sources_setup_audit_hooks_text));
    CHECK_EQ_U64(test, fixed.is_error, 0U);
    CHECK_EQ_STR(test, sources_setup_audit_hooks_text, reply);
    CHECK(test, sources_setup_audit_last_viewed(&sources_setup_audit_hooks_bench, &viewed));
    CHECK_EQ_U64(test, viewed.outcome, 1U);
    CHECK_EQ_U64(test, viewed.action, 3U);
    CHECK_EQ_U64(test, viewed.items, 1U);
    return true;
}

static void sources_setup_audit_t_hooks_product_missing_refused(ctest_t *test) {
    static const sources_setup_audit_hooks_row row = {
        .args = "{\"source\":\"hooks\",\"account_hash\":\"x\"}",
        .reply = "Refused: product must be 1 or 2.\n", .outcome = 4U};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_hooks_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        CHECK(test, sources_setup_audit_hooks_row_apply(test, &row, tool));
    }
}

static void sources_setup_audit_t_hooks_product_invalid_refused(ctest_t *test) {
    static const sources_setup_audit_hooks_row rows[] = {
        {.args = "{\"source\":\"hooks\",\"product\":\"1\",\"account_hash\":\"x\"}",
         .reply = "Refused: product must be 1 or 2.\n", .outcome = 4U},
        {.args = "{\"source\":\"hooks\",\"product\":true,\"account_hash\":\"x\"}",
         .reply = "Refused: product must be 1 or 2.\n", .outcome = 4U},
        {.args = "{\"source\":\"hooks\",\"product\":null,\"account_hash\":\"x\"}",
         .reply = "Refused: product must be 1 or 2.\n", .outcome = 4U},
        {.args = "{\"source\":\"hooks\",\"product\":-1,\"account_hash\":\"x\"}",
         .reply = "Refused: product must be 1 or 2.\n", .outcome = 4U},
        {.args = "{\"source\":\"hooks\",\"product\":0,\"account_hash\":\"x\"}",
         .reply = "Refused: product must be 1 or 2.\n", .outcome = 4U},
        {.args = "{\"source\":\"hooks\",\"product\":3,\"account_hash\":\"x\"}",
         .reply = "Refused: product must be 1 or 2.\n", .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_hooks_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
            CHECK(test, sources_setup_audit_hooks_row_apply(test, &rows[index], tool));
        }
    }
}

static void sources_setup_audit_t_hooks_account_hash_missing_refused(ctest_t *test) {
    static const sources_setup_audit_hooks_row row = {
        .args = "{\"source\":\"hooks\",\"product\":1}",
        .reply = "Refused: account_hash must be 64 lowercase hex digits.\n",
        .outcome = 4U};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_hooks_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        CHECK(test, sources_setup_audit_hooks_row_apply(test, &row, tool));
    }
}

static void sources_setup_audit_t_hooks_account_hash_wrong_type_refused(ctest_t *test) {
    static const sources_setup_audit_hooks_row rows[] = {
        {.args = "{\"source\":\"hooks\",\"product\":1,\"account_hash\":1}",
         .reply = "Refused: account_hash must be 64 lowercase hex digits.\n",
         .outcome = 4U},
        {.args = "{\"source\":\"hooks\",\"product\":1,\"account_hash\":true}",
         .reply = "Refused: account_hash must be 64 lowercase hex digits.\n",
         .outcome = 4U},
        {.args = "{\"source\":\"hooks\",\"product\":1,\"account_hash\":null}",
         .reply = "Refused: account_hash must be 64 lowercase hex digits.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_hooks_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
            CHECK(test, sources_setup_audit_hooks_row_apply(test, &rows[index], tool));
        }
    }
}

static void sources_setup_audit_t_hooks_account_hash_63_refused(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_hooks_bench));
    CHECK(test, sources_setup_audit_hooks_hash_refused(test, sources_setup_audit_hooks_hash_63));
}

static void sources_setup_audit_t_hooks_account_hash_65_refused(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_hooks_bench));
    CHECK(test, sources_setup_audit_hooks_hash_refused(test, sources_setup_audit_hooks_hash_65));
}

static void sources_setup_audit_t_hooks_account_hash_upper_refused(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_hooks_bench));
    CHECK(test, sources_setup_audit_hooks_hash_refused(test, sources_setup_audit_hooks_hash_upper));
}

static void sources_setup_audit_t_hooks_account_hash_non_hex_refused(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_hooks_bench));
    CHECK(test, sources_setup_audit_hooks_hash_refused(test, sources_setup_audit_hooks_hash_nonhex));
}

static void sources_setup_audit_t_hooks_account_hash_zero_refused(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_hooks_bench));
    CHECK(test, sources_setup_audit_hooks_hash_refused(test, sources_setup_audit_hooks_hash_zero));
}

static void sources_setup_audit_t_hooks_product_one_and_two_accepted(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_hooks_bench));
    CHECK(test, sources_setup_audit_hooks_allowed(test, sources_setup_audit_hooks_args_one,
                                                  "Added webhook account.\n"));
    CHECK(test, sources_setup_audit_hooks_allowed(test, sources_setup_audit_hooks_args_two,
                                                  "Added webhook account.\n"));
    CHECK_EQ_U64(test, hooks_in_account_count(sources_setup_bench_hooks()), 2U);
}

CTEST_SUITE("sources_setup_audit_callers_hooks",
            {"hooks_product_missing_refused", sources_setup_audit_t_hooks_product_missing_refused},
            {"hooks_product_invalid_refused", sources_setup_audit_t_hooks_product_invalid_refused},
            {"hooks_account_hash_missing_refused", sources_setup_audit_t_hooks_account_hash_missing_refused},
            {"hooks_account_hash_wrong_type_refused",
             sources_setup_audit_t_hooks_account_hash_wrong_type_refused},
            {"hooks_account_hash_63_refused", sources_setup_audit_t_hooks_account_hash_63_refused},
            {"hooks_account_hash_65_refused", sources_setup_audit_t_hooks_account_hash_65_refused},
            {"hooks_account_hash_upper_refused", sources_setup_audit_t_hooks_account_hash_upper_refused},
            {"hooks_account_hash_non_hex_refused", sources_setup_audit_t_hooks_account_hash_non_hex_refused},
            {"hooks_account_hash_zero_refused", sources_setup_audit_t_hooks_account_hash_zero_refused},
            {"hooks_product_one_and_two_accepted", sources_setup_audit_t_hooks_product_one_and_two_accepted})
