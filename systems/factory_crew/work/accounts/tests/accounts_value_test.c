#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/accounts/tests/accounts_bench.h"

typedef struct value_case {
    uint8_t what;
    uint8_t result;
    uint64_t value;
} value_case;

typedef struct account_case {
    uint64_t value;
    uint64_t version;
    uint32_t name_bytes;
    uint8_t seal;
    uint8_t result;
} account_case;

static const value_case changes[] = {
    {CREW_ASK_GOAL, CREW_DONE, 0},           {CREW_ASK_GOAL, CREW_BAD_VALUE, 1001},
    {CREW_ASK_GOAL, CREW_DONE, 1000},        {CREW_ASK_GOAL, CREW_BAD_VALUE, UINT64_C(4294967297)},
    {CREW_ASK_RESERVE, CREW_DONE, 0},        {CREW_ASK_RESERVE, CREW_BAD_VALUE, 1001},
    {CREW_ASK_RESERVE, CREW_DONE, 1000},     {CREW_ASK_RUNS, CREW_BAD_VALUE, 0},
    {CREW_ASK_RUNS, CREW_DONE, 1},           {CREW_ASK_RUNS, CREW_BAD_VALUE, 65},
    {CREW_ASK_RUNS, CREW_DONE, 64},          {CREW_ASK_WORD, CREW_DONE, CREW_WORD_RUN},
    {CREW_ASK_WORD, CREW_BAD_VALUE, 5},      {CREW_ASK_WORD, CREW_DONE, CREW_NO_WORD},
    {CREW_ASK_WORD, CREW_DONE, CREW_WORD_MORE}, {CREW_ASK_CLOSE, CREW_BAD_VALUE, 1},
};

static const account_case accounts[] = {
    {0x000101, 0, 1, 0, CREW_DONE},        {0x010220, UINT32_MAX, 64, 0, CREW_DONE},
    {0x000100, 0, 4, 0, CREW_BAD_VALUE},   {0x000121, 0, 4, 0, CREW_BAD_VALUE},
    {0x000001, 0, 4, 0, CREW_BAD_VALUE},   {0x000301, 0, 4, 0, CREW_BAD_VALUE},
    {0x020101, 0, 4, 0, CREW_BAD_VALUE},   {0x1000101, 0, 4, 0, CREW_BAD_VALUE},
    {0x000101, 0, 0, 0, CREW_BAD_VALUE},   {0x000101, 0, 65, 0, CREW_BAD_VALUE},
    {0x000101, 0, 104, 2, CREW_DONE},      {0x000101, 0, 105, 2, CREW_BAD_VALUE},
    {0x000101, UINT64_C(4294967296), 4, 0, CREW_BAD_VALUE},
};

static uint64_t value_now(const accounts_row *row, uint8_t what) {
    if (what == CREW_ASK_GOAL) return row->goal_milli;
    if (what == CREW_ASK_RESERVE) return row->reserve_milli;
    return what == CREW_ASK_RUNS ? row->runs_at_once : row->word;
}

static void t_each_value_has_its_edges(ctest_t *test) {
    uint64_t account;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    for (uint32_t index = 0; index < sizeof changes / sizeof changes[0]; index++) {
        const value_case *one = &changes[index];
        const accounts_row *row = accounts_find(accounts_bench_book(), account);
        uint64_t before = row == NULL ? 0 : value_now(row, one->what);
        CHECK_EQ_U64(test, accounts_bench_say(one->what, BENCH_OWNER, account, one->value), one->result);
        if (row == NULL) return;
        CHECK_EQ_U64(test, value_now(row, one->what), one->result == CREW_DONE ? one->value : before);
        CHECK_EQ_U64(test, row->is_closed, 0);
    }
}

static void t_an_account_with_a_bad_value_is_refused(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof accounts / sizeof accounts[0]; index++) {
        const account_case *one = &accounts[index];
        char name[128] = {0};
        crew_asked asked = {.what = CREW_ASK_ACCOUNT, .person = BENCH_OWNER, .about = 5, .second = one->version,
                            .value = one->value, .text_seal = one->seal};
        const accounts_row *row = &accounts_bench_book()->rows[0];
        CHECK(test, accounts_bench_open());
        memset(name, 'n', one->name_bytes);
        CHECK_EQ_U64(test, accounts_bench_ask(&asked, name), one->result);
        CHECK_EQ_U64(test, accounts_bench_count(CREW_KIND_ACCOUNT_ADDED), one->result == CREW_DONE ? 1 : 0);
        if (one->result != CREW_DONE) continue;
        CHECK_EQ_U64(test, row->vendor | (uint64_t)row->basis << 8u | (uint64_t)row->own_work << 16u, one->value);
        CHECK_EQ_U64(test, row->login_version, one->version);
        CHECK_EQ_U64(test, row->login, 5);
        CHECK_EQ_U64(test, row->name_seal, one->seal);
        CHECK_EQ_MEM(test, row->name, row->name_bytes, name, one->name_bytes);
    }
}

static void t_a_word_ends_at_its_time(ctest_t *test) {
    crew_asked asked = {.what = CREW_ASK_WORD, .person = BENCH_OWNER, .value = CREW_WORD_STOP};
    const accounts_row *row = &accounts_bench_book()->rows[0];
    CHECK(test, accounts_bench_open());
    asked.about = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    asked.until_us = accounts_bench_now();
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, ""), CREW_BAD_VALUE);
    asked.until_us++;
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, ""), CREW_DONE);
    CHECK_EQ_U64(test, accounts_word(row, asked.until_us - 1), CREW_WORD_STOP);
    CHECK_EQ_U64(test, accounts_word(row, asked.until_us), CREW_NO_WORD);
    asked.until_us = 0;
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, ""), CREW_DONE);
    CHECK_EQ_U64(test, accounts_word(row, INT64_MAX), CREW_WORD_STOP);
    asked.value = CREW_NO_WORD;
    asked.until_us = 1;
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, ""), CREW_DONE);
    CHECK_EQ_I64(test, row->word_until_us, 0);
}

static void t_only_a_word_has_an_end(ctest_t *test) {
    static const crew_asked asks[] = {{.what = CREW_ASK_GOAL, .value = 700}, {.what = CREW_ASK_RESERVE, .value = 10},
                                      {.what = CREW_ASK_RUNS, .value = 2}, {.what = CREW_ASK_WORD, .value = CREW_NO_WORD}};
    uint64_t account;
    CHECK(test, accounts_bench_open());
    account = accounts_bench_add(BENCH_OWNER, CREW_ANTHROPIC);
    for (uint32_t index = 0; index < 2 * sizeof asks / sizeof asks[0]; index++) {
        crew_asked asked = asks[index / 2];
        crew_account_changed changed = {.until_us = 1};
        asked.person = BENCH_OWNER;
        asked.about = account;
        asked.until_us = index % 2 == 0 ? 1 : accounts_bench_now() + BENCH_SECOND_US;
        CHECK_EQ_U64(test, accounts_bench_ask(&asked, ""), CREW_DONE);
        CHECK(test, accounts_bench_output(CREW_KIND_ACCOUNT_CHANGED, 0, &changed, sizeof changed));
        CHECK_EQ_I64(test, changed.until_us, 0);
    }
}

static void t_a_vendor_rule_is_the_word_of_an_owner_of_the_factory(ctest_t *test) {
    static const char digest[] = "00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff";
    crew_asked asked = {.what = CREW_ASK_VENDOR_RULE, .person = BENCH_GUEST, .about = 77,
                        .value = UINT64_C(0x0203010202)};
    const crew_vendor_rule *rule;
    CHECK(test, accounts_bench_open());
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, digest), CREW_NOT_YOURS);
    asked.person = BENCH_SECOND_OWNER;
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, digest), CREW_DONE);
    rule = accounts_rule(accounts_bench_book(), CREW_GOOGLE);
    CHECK(test, rule != NULL);
    if (rule == NULL) return;
    CHECK_EQ_I64(test, rule->read_us, 77);
    CHECK_EQ_U64(test, rule->person, BENCH_SECOND_OWNER);
    CHECK_EQ_U64(test, rule->own_program_only, CREW_NO);
    CHECK_EQ_U64(test, rule->login_on_server, CREW_YES);
    CHECK_EQ_U64(test, rule->account_change, CREW_CHANGE_BY_ITSELF);
    CHECK_EQ_U64(test, rule->public_code, CREW_NO);
    CHECK_EQ_U64(test, rule->page_digest[0], 0);
    CHECK_EQ_U64(test, rule->page_digest[31], 0xFF);
}

static void t_a_vendor_rule_with_a_bad_value_is_refused(ctest_t *test) {
    static const uint64_t values[] = {0x0, 0x21, 0x0301, 0x030001, 0x04000001, UINT64_C(0x0300000001), UINT64_C(0x010000000001)};
    static const char digest[] = "00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff";
    static const char *const digests[] = {"", "00ff", "00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00fg",
                                          "g0ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff",
                                          "00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff00ff0"};
    crew_asked asked = {.what = CREW_ASK_VENDOR_RULE, .person = BENCH_OWNER};
    CHECK(test, accounts_bench_open());
    for (uint32_t index = 0; index < sizeof values / sizeof values[0]; index++) {
        asked.value = values[index];
        CHECK_EQ_U64(test, accounts_bench_ask(&asked, digest), CREW_BAD_VALUE);
        CHECK_EQ_U64(test, accounts_bench_outputs(), 1);
    }
    asked.value = CREW_ANTHROPIC;
    for (uint32_t index = 0; index < sizeof digests / sizeof digests[0]; index++) {
        CHECK_EQ_U64(test, accounts_bench_ask(&asked, digests[index]), CREW_BAD_VALUE);
    }
    CHECK_EQ_U64(test, accounts_bench_ask(&asked, digest), CREW_DONE);
}

CTEST_SUITE("accounts_value",
            {"each_value_has_its_edges", t_each_value_has_its_edges},
            {"an_account_with_a_bad_value_is_refused", t_an_account_with_a_bad_value_is_refused},
            {"a_word_ends_at_its_time", t_a_word_ends_at_its_time},
            {"only_a_word_has_an_end", t_only_a_word_has_an_end},
            {"a_vendor_rule_is_the_word_of_an_owner_of_the_factory", t_a_vendor_rule_is_the_word_of_an_owner_of_the_factory},
            {"a_vendor_rule_with_a_bad_value_is_refused", t_a_vendor_rule_with_a_bad_value_is_refused})
