#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/sources_setup/tests/sources_setup_bench.h"

typedef struct sources_setup_audit_callers_row {
    const char *args;
    const char *reply;
    uint8_t outcome;
    uint8_t reserved[7];
} sources_setup_audit_callers_row;

typedef struct sources_setup_audit_callers_template {
    const char *head;
    const char *tail;
    const char *reply;
} sources_setup_audit_callers_template;

static sources_setup_bench sources_setup_audit_callers_bench;
static char sources_setup_audit_callers_text[1024];
static char sources_setup_audit_callers_args[256];

static const sources_setup_audit_callers_template sources_setup_audit_callers_site_template = {
    "{\"source\":\"submit\",\"site\":\"", "\"}", "Refused: site must be 1 to 32 bytes of [a-z0-9_-].\n"};

static bool sources_setup_audit_callers_build(const sources_setup_audit_callers_template *tpl,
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

static bool sources_setup_audit_callers_row_apply(ctest_t *test, const sources_setup_audit_callers_row *row,
                                                  uint16_t tool) {
    sources_setup_audit_case spec = {.tool = tool, .outcome = row->outcome, .args = row->args,
                                     .reply = row->reply};
    return sources_setup_audit_refuse(test, &sources_setup_audit_callers_bench, &spec);
}

static bool sources_setup_audit_callers_value_refuse(ctest_t *test, const sources_setup_audit_callers_template *tpl,
                                                     uint16_t tool, const char *value) {
    sources_setup_audit_case spec = {.tool = tool, .outcome = 4U,
                                     .args = sources_setup_audit_callers_args, .reply = tpl->reply};
    if (!sources_setup_audit_callers_build(tpl, value, sources_setup_audit_callers_args,
                                           sizeof sources_setup_audit_callers_args)) return false;
    return sources_setup_audit_refuse(test, &sources_setup_audit_callers_bench, &spec);
}

static bool sources_setup_audit_callers_allowed(ctest_t *test, uint16_t tool, const char *args, const char *reply) {
    call_reply fixed;
    sources_setup_viewed viewed;
    CHECK(test, sources_setup_audit_call(&sources_setup_audit_callers_bench, tool, args));
    CHECK(test, sources_setup_audit_last_reply(&sources_setup_audit_callers_bench, &fixed,
                                               sources_setup_audit_callers_text,
                                               sizeof sources_setup_audit_callers_text));
    CHECK_EQ_U64(test, fixed.is_error, 0U);
    CHECK_EQ_STR(test, sources_setup_audit_callers_text, reply);
    CHECK(test, sources_setup_audit_last_viewed(&sources_setup_audit_callers_bench, &viewed));
    CHECK_EQ_U64(test, viewed.outcome, 1U);
    CHECK_EQ_U64(test, viewed.action, (uint64_t)tool - 1U);
    CHECK_EQ_U64(test, viewed.items, 1U);
    CHECK_EQ_U64(test, sources_setup_audit_kind_count(&sources_setup_audit_callers_bench,
                                                      SOURCES_SETUP_VIEWED), 1U);
    CHECK_EQ_U64(test, sources_setup_audit_kind_count(&sources_setup_audit_callers_bench,
                                                      SOURCES_CALL_REPLY), 1U);
    return true;
}

static void sources_setup_audit_t_caller_unknown_key_refused(ctest_t *test) {
    static const sources_setup_audit_callers_row row = {
        .args = "{\"bogus\":1}", .reply = "Invalid: unknown or duplicate argument.\n",
        .outcome = 4U};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        CHECK(test, sources_setup_audit_callers_row_apply(test, &row, tool));
    }
}

static void sources_setup_audit_t_caller_duplicate_key_malformed(ctest_t *test) {
    static const sources_setup_audit_callers_row rows[] = {
        {.args = "{\"source\":\"telegram\",\"source\":\"hooks\"}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U},
        {.args = "{\"source\":\"submit\",\"person\":1,\"person\":2}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U},
        {.args = "{\"source\":\"submit\",\"site\":\"one\",\"site\":\"two\"}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U},
        {.args = "{\"source\":\"hooks\",\"product\":1,\"product\":2}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U},
        {.args = "{\"source\":\"hooks\",\"account_hash\":\"a\",\"account_hash\":\"b\"}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U},
        {.args = "{\"source\":\"telegram\",\"chat_hash\":\"a\",\"chat_hash\":\"b\"}",
         .reply = "Invalid: malformed JSON arguments.\n", .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
            CHECK(test, sources_setup_audit_callers_row_apply(test, &rows[index], tool));
        }
    }
}

static void sources_setup_audit_t_caller_missing_source_refused(ctest_t *test) {
    static const sources_setup_audit_callers_row rows[] = {
        {.args = "{}", .reply = "Refused: invalid source name.\n", .outcome = 4U},
        {.args = "{\"person\":1}", .reply = "Refused: invalid source name.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
            CHECK(test, sources_setup_audit_callers_row_apply(test, &rows[index], tool));
        }
    }
}

static void sources_setup_audit_t_caller_source_wrong_type_refused(ctest_t *test) {
    static const sources_setup_audit_callers_row rows[] = {
        {.args = "{\"source\":1}", .reply = "Refused: invalid source name.\n",
         .outcome = 4U},
        {.args = "{\"source\":true}", .reply = "Refused: invalid source name.\n",
         .outcome = 4U},
        {.args = "{\"source\":null}", .reply = "Refused: invalid source name.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
            CHECK(test, sources_setup_audit_callers_row_apply(test, &rows[index], tool));
        }
    }
}

static void sources_setup_audit_t_caller_unknown_source_refused(ctest_t *test) {
    static const sources_setup_audit_callers_row rows[] = {
        {.args = "{\"source\":\"bogus\"}", .reply = "Refused: invalid source name.\n",
         .outcome = 4U},
        {.args = "{\"source\":\"Telegram\"}", .reply = "Refused: invalid source name.\n",
         .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
            CHECK(test, sources_setup_audit_callers_row_apply(test, &rows[index], tool));
        }
    }
}

static void sources_setup_audit_t_caller_reviews_no_list_refused(ctest_t *test) {
    static const sources_setup_audit_callers_row row = {
        .args = "{\"source\":\"reviews\"}", .reply = "Refused: source has no caller list.\n",
        .outcome = 4U};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        CHECK(test, sources_setup_audit_callers_row_apply(test, &row, tool));
    }
}

static void sources_setup_audit_t_submit_caller_missing_both_refused(ctest_t *test) {
    static const sources_setup_audit_callers_row row = {
        .args = "{\"source\":\"submit\"}", .reply = "Refused: pass either person or site for submit.\n",
        .outcome = 4U};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        CHECK(test, sources_setup_audit_callers_row_apply(test, &row, tool));
    }
}

static void sources_setup_audit_t_submit_caller_both_refused(ctest_t *test) {
    static const sources_setup_audit_callers_row row = {
        .args = "{\"source\":\"submit\",\"person\":1,\"site\":\"mail\"}",
        .reply = "Refused: pass either person or site for submit.\n", .outcome = 4U};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        CHECK(test, sources_setup_audit_callers_row_apply(test, &row, tool));
    }
}

static void sources_setup_audit_t_submit_caller_person_wrong_type_refused(ctest_t *test) {
    static const sources_setup_audit_callers_row rows[] = {
        {.args = "{\"source\":\"submit\",\"person\":\"1\"}", .reply = "Refused: invalid person.\n",
         .outcome = 4U},
        {.args = "{\"source\":\"submit\",\"person\":true}", .reply = "Refused: invalid person.\n",
         .outcome = 4U},
        {.args = "{\"source\":\"submit\",\"person\":null}", .reply = "Refused: invalid person.\n",
         .outcome = 4U},
        {.args = "{\"source\":\"submit\",\"person\":-1}", .reply = "Refused: invalid person.\n",
         .outcome = 4U},
        {.args = "{\"source\":\"submit\",\"person\":9223372036854775808}",
         .reply = "Refused: invalid person.\n", .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
            CHECK(test, sources_setup_audit_callers_row_apply(test, &rows[index], tool));
        }
    }
}

static void sources_setup_audit_t_submit_caller_person_zero_refused(ctest_t *test) {
    static const sources_setup_audit_callers_row rows[] = {
        {.args = "{\"source\":\"submit\",\"person\":0}", .reply = "Refused: person must be at least 1.\n",
         .outcome = 4U},
        {.args = "{\"source\":\"submit\",\"person\":4294967296}",
         .reply = "Refused: person must be at least 1.\n", .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
            CHECK(test, sources_setup_audit_callers_row_apply(test, &rows[index], tool));
        }
    }
}

static void sources_setup_audit_t_submit_caller_site_wrong_type_refused(ctest_t *test) {
    static const sources_setup_audit_callers_row rows[] = {
        {.args = "{\"source\":\"submit\",\"site\":1}",
         .reply = "Refused: pass either person or site for submit.\n", .outcome = 4U},
        {.args = "{\"source\":\"submit\",\"person\":1,\"site\":1}",
         .reply = "Refused: pass either person or site for submit.\n", .outcome = 4U}};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
            CHECK(test, sources_setup_audit_callers_row_apply(test, &rows[index], tool));
        }
    }
}

static void sources_setup_audit_t_submit_site_invalid_refused(ctest_t *test) {
    static const char *const sites[] = {
        "", "Site", "site name", "site.name", "site/name", "site@name", "site+name", "site:name",
        "\\u00e9", "\\u0000", "\\n", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        for (uint32_t index = 0; index < sizeof sites / sizeof sites[0]; index++) {
            CHECK(test, sources_setup_audit_callers_value_refuse(test, &sources_setup_audit_callers_site_template,
                                                                 tool, sites[index]));
        }
    }
}

static void sources_setup_audit_t_submit_site_33_bytes_refused(ctest_t *test) {
    static const char site[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    for (uint16_t tool = 4U; tool <= 5U; tool++) {
        CHECK(test, sources_setup_audit_callers_value_refuse(test, &sources_setup_audit_callers_site_template,
                                                             tool, site));
    }
}

static void sources_setup_audit_t_submit_caller_person_missing_site_added(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    CHECK(test, sources_setup_audit_callers_allowed(test, 4U, "{\"source\":\"submit\",\"site\":\"mail_one\"}",
                                                    "Added submit site.\n"));
    CHECK_EQ_U64(test, submit_ask_site_count(sources_setup_bench_submit()), 1U);
}

static void sources_setup_audit_t_submit_caller_site_missing_worker_added(ctest_t *test) {
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    CHECK(test, sources_setup_audit_callers_allowed(test, 4U, "{\"source\":\"submit\",\"person\":7}",
                                                    "Added submit worker.\n"));
    CHECK_EQ_U64(test, submit_ask_worker_count(sources_setup_bench_submit()), 1U);
}

static void sources_setup_audit_t_submit_site_32_bytes_added(ctest_t *test) {
    static const char site[] = "abcdefghijklmnopqrstuvwxyz012345";
    core_str_t site_text = {.ptr = site, .len = 32U};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    CHECK(test, sources_setup_audit_callers_allowed(test, 4U,
                                                    "{\"source\":\"submit\",\"site\":\"abcdefghijklmnopqrstuvwxyz012345\"}",
                                                    "Added submit site.\n"));
    CHECK_EQ_U64(test, submit_ask_site_count(sources_setup_bench_submit()), 1U);
    CHECK(test, submit_ask_site_allowed(sources_setup_bench_submit(), site_text));
}

static void sources_setup_audit_t_submit_site_allowed_classes_added(ctest_t *test) {
    static const char *const sites[] = {"lower", "digits01234", "under_score", "hy-phen"};
    CHECK(test, sources_setup_audit_open(&sources_setup_audit_callers_bench));
    for (uint32_t index = 0; index < sizeof sites / sizeof sites[0]; index++) {
        char *args = sources_setup_audit_callers_args;
        CHECK(test, sources_setup_audit_callers_build(&sources_setup_audit_callers_site_template, sites[index],
                                                      args, sizeof sources_setup_audit_callers_args));
        CHECK(test, sources_setup_audit_callers_allowed(test, 4U, args, "Added submit site.\n"));
    }
    CHECK_EQ_U64(test, submit_ask_site_count(sources_setup_bench_submit()), 4U);
}

CTEST_SUITE("sources_setup_audit_callers_args",
            {"caller_unknown_key_refused", sources_setup_audit_t_caller_unknown_key_refused},
            {"caller_duplicate_key_malformed", sources_setup_audit_t_caller_duplicate_key_malformed},
            {"caller_missing_source_refused", sources_setup_audit_t_caller_missing_source_refused},
            {"caller_source_wrong_type_refused", sources_setup_audit_t_caller_source_wrong_type_refused},
            {"caller_unknown_source_refused", sources_setup_audit_t_caller_unknown_source_refused},
            {"caller_reviews_no_list_refused", sources_setup_audit_t_caller_reviews_no_list_refused},
            {"submit_caller_missing_both_refused", sources_setup_audit_t_submit_caller_missing_both_refused},
            {"submit_caller_both_refused", sources_setup_audit_t_submit_caller_both_refused},
            {"submit_caller_person_wrong_type_refused", sources_setup_audit_t_submit_caller_person_wrong_type_refused},
            {"submit_caller_person_zero_refused", sources_setup_audit_t_submit_caller_person_zero_refused},
            {"submit_caller_site_wrong_type_refused", sources_setup_audit_t_submit_caller_site_wrong_type_refused},
            {"submit_site_invalid_refused", sources_setup_audit_t_submit_site_invalid_refused},
            {"submit_site_33_bytes_refused", sources_setup_audit_t_submit_site_33_bytes_refused},
            {"submit_caller_person_missing_site_added", sources_setup_audit_t_submit_caller_person_missing_site_added},
            {"submit_caller_site_missing_worker_added", sources_setup_audit_t_submit_caller_site_missing_worker_added},
            {"submit_site_32_bytes_added", sources_setup_audit_t_submit_site_32_bytes_added},
            {"submit_site_allowed_classes_added", sources_setup_audit_t_submit_site_allowed_classes_added})
