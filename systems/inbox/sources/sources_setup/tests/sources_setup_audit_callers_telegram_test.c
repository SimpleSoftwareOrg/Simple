#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/sources_setup/tests/sources_setup_bench.h"

typedef struct sources_setup_audit_telegram_row {
    const char *args;
    const char *reply;
    uint8_t outcome;
    uint8_t reserved[7];
} sources_setup_audit_telegram_row;

typedef struct sources_setup_audit_telegram_template {
    const char *head;
    const char *tail;
    const char *reply;
} sources_setup_audit_telegram_template;

static sources_setup_bench sources_setup_audit_telegram_bench;
static char sources_setup_audit_telegram_args[256];

static const sources_setup_audit_telegram_template sources_setup_audit_telegram_template_value = {
    "{\"source\":\"telegram\",\"chat_hash\":\"", "\"}",
    "Refused: chat_hash must be 64 lowercase hex digits.\n"};
static const char sources_setup_audit_telegram_hash_63[] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcde";
static const char sources_setup_audit_telegram_hash_65[] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0";
static const char sources_setup_audit_telegram_hash_upper[] =
    "0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF";
static const char sources_setup_audit_telegram_hash_nonhex[] =
    "g123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
static const char sources_setup_audit_telegram_hash_zero[] =
    "0000000000000000000000000000000000000000000000000000000000000000";

static bool sources_setup_audit_telegram_build(const sources_setup_audit_telegram_template *tpl,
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

static bool sources_setup_audit_telegram_row_apply(ctest_t *test, const sources_setup_audit_telegram_row *row,
                                                   uint16_t tool) {
    sources_setup_audit_case spec = {.tool = tool, .outcome = row->outcome, .args = row->args,
                                     .reply = row->reply};
    return sources_setup_audit_refuse(test, &sources_setup_audit_telegram_bench, &spec);
}

static bool sources_setup_audit_telegram_hash_refused(ctest_t *test, const char *hash) {
    sources_setup_audit_case spec = {.outcome = 4U,
                                     .args = sources_setup_audit_telegram_args,
                                     .reply = sources_setup_audit_telegram_template_value.reply};
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        spec.tool = tool;
        if (!sources_setup_audit_telegram_build(&sources_setup_audit_telegram_template_value, hash,
                                                sources_setup_audit_telegram_args,
                                                sizeof sources_setup_audit_telegram_args)) return false;
        if (!sources_setup_audit_refuse(test, &sources_setup_audit_telegram_bench, &spec)) return false;
    }
    return true;
}

static void sources_setup_audit_t_telegram_chat_hash_missing_refused(ctest_t *test) {
    static const sources_setup_audit_telegram_row row = {
        .args = "{\"source\":\"telegram\"}",
        .reply = "Refused: chat_hash must be 64 lowercase hex digits.\n",
        .outcome = 4U};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_telegram_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        CHECK(test, sources_setup_audit_telegram_row_apply(test, &row, tool));
    }
}

static void sources_setup_audit_t_telegram_chat_hash_wrong_type_refused(ctest_t *test) {
    static const sources_setup_audit_telegram_row rows[] = {
        {.args = "{\"source\":\"telegram\",\"chat_hash\":1}",
         .reply = "Refused: chat_hash must be 64 lowercase hex digits.\n",
         .outcome = 4U},
        {.args = "{\"source\":\"telegram\",\"chat_hash\":true}",
         .reply = "Refused: chat_hash must be 64 lowercase hex digits.\n",
         .outcome = 4U},
        {.args = "{\"source\":\"telegram\",\"chat_hash\":null}",
         .reply = "Refused: chat_hash must be 64 lowercase hex digits.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_telegram_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
            CHECK(test, sources_setup_audit_telegram_row_apply(test, &rows[index], tool));
        }
    }
}

static void sources_setup_audit_t_telegram_chat_hash_63_refused(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_telegram_bench));
    CHECK(test, sources_setup_audit_telegram_hash_refused(test, sources_setup_audit_telegram_hash_63));
}

static void sources_setup_audit_t_telegram_chat_hash_65_refused(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_telegram_bench));
    CHECK(test, sources_setup_audit_telegram_hash_refused(test, sources_setup_audit_telegram_hash_65));
}

static void sources_setup_audit_t_telegram_chat_hash_upper_refused(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_telegram_bench));
    CHECK(test, sources_setup_audit_telegram_hash_refused(test, sources_setup_audit_telegram_hash_upper));
}

static void sources_setup_audit_t_telegram_chat_hash_non_hex_refused(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_telegram_bench));
    CHECK(test, sources_setup_audit_telegram_hash_refused(test, sources_setup_audit_telegram_hash_nonhex));
}

static void sources_setup_audit_t_telegram_chat_hash_zero_refused(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_telegram_bench));
    CHECK(test, sources_setup_audit_telegram_hash_refused(test, sources_setup_audit_telegram_hash_zero));
}

CTEST_SUITE("sources_setup_audit_callers_telegram",
            {"telegram_chat_hash_missing_refused", sources_setup_audit_t_telegram_chat_hash_missing_refused},
            {"telegram_chat_hash_wrong_type_refused",
             sources_setup_audit_t_telegram_chat_hash_wrong_type_refused},
            {"telegram_chat_hash_63_refused", sources_setup_audit_t_telegram_chat_hash_63_refused},
            {"telegram_chat_hash_65_refused", sources_setup_audit_t_telegram_chat_hash_65_refused},
            {"telegram_chat_hash_upper_refused", sources_setup_audit_t_telegram_chat_hash_upper_refused},
            {"telegram_chat_hash_non_hex_refused", sources_setup_audit_t_telegram_chat_hash_non_hex_refused},
            {"telegram_chat_hash_zero_refused", sources_setup_audit_t_telegram_chat_hash_zero_refused})
