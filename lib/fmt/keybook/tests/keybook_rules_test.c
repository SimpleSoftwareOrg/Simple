#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keybook/tests/keybook_bench.h"

static char text[1100];
static keybook_rule table[33];
static char names[33][8];

static keybook_rule sample(void) {
    return (keybook_rule){1, 1, 1, 1, "DEMO_TOKEN", {"api.example.com"}, "Service", "Title", "Hint"};
}

static bool sample_ok(const keybook_rule *rule) { return keybook_rules_ok(rule, 1); }

static void t_a_sound_table_is_accepted(ctest_t *test) {
    keybook_rule rows[2] = {sample(), sample()};
    rows[1].number = 32;
    rows[1].name = "OTHER_TOKEN";
    rows[1].host_count = 0;
    rows[1].account = 2;
    rows[1].form = 4;
    CHECK(test, keybook_rules_ok(rows, 2));
    CHECK(test, !keybook_rules_ok(NULL, 1));
}

static void t_a_repeated_number_or_name_is_refused(ctest_t *test) {
    keybook_rule rows[2] = {sample(), sample()};
    rows[1].number = 2;
    CHECK(test, !keybook_rules_ok(rows, 2));
    rows[1].number = 1;
    rows[1].name = "OTHER_TOKEN";
    CHECK(test, !keybook_rules_ok(rows, 2));
}

static void t_32_rows_fit_and_33_are_refused(ctest_t *test) {
    for (uint32_t index = 0; index < 33; index++) {
        memcpy(names[index], keybook_bench_name(index), 7);
        table[index] = sample();
        table[index].number = index + 1u;
        table[index].name = names[index];
    }
    CHECK(test, keybook_rules_ok(table, 32));
    table[31].number = 33;
    CHECK(test, !keybook_rules_ok(table, 32));
    table[31].number = 32;
    CHECK(test, !keybook_rules_ok(table, 33));
}

static void t_numbers_forms_accounts_and_names_have_limits(ctest_t *test) {
    keybook_rule rule = sample();
    rule.number = 0;
    CHECK(test, !sample_ok(&rule));
    rule.number = 33;
    CHECK(test, !sample_ok(&rule));
    rule = sample();
    rule.form = 0;
    CHECK(test, !sample_ok(&rule));
    rule.form = 5;
    CHECK(test, !sample_ok(&rule));
    rule = sample();
    rule.account = KEYBOOK_ACCOUNT_STAFF;
    CHECK(test, sample_ok(&rule));
    rule.account = 4;
    CHECK(test, !sample_ok(&rule));
    rule = sample();
    rule.name = "A_HOSTS";
    CHECK(test, !sample_ok(&rule));
    rule.name = NULL;
    CHECK(test, !sample_ok(&rule));
}

static bool host_accepted(const char *host) {
    keybook_rule rule = sample();
    rule.hosts[0] = host;
    return sample_ok(&rule);
}

static void t_a_host_follows_the_credentials_file_rule(ctest_t *test) {
    static const char *const bad[] = {"", "API.example.com", ".a", "a.", "-a", "a-", "a.example:443",
                                      "a.example,b.example", "a.example\nB=1", "a b", "a/b"};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK(test, !host_accepted(bad[index]));
    }
    CHECK(test, !host_accepted(NULL));
    memset(text, 'a', 254);
    text[254] = '\0';
    CHECK(test, !host_accepted(text));
    text[253] = '\0';
    CHECK(test, host_accepted(text));
}

static void t_four_hosts_fit_and_five_or_a_repeat_are_refused(ctest_t *test) {
    keybook_rule rule = sample();
    rule.hosts[1] = "b.example";
    rule.hosts[2] = "c.example";
    rule.hosts[3] = "d.example";
    rule.host_count = 4;
    CHECK(test, sample_ok(&rule));
    rule.host_count = 5;
    CHECK(test, !sample_ok(&rule));
    rule.host_count = 4;
    rule.hosts[3] = "b.example";
    CHECK(test, !sample_ok(&rule));
}

static void t_display_texts_hold_80_bytes(ctest_t *test) {
    memset(text, 'a', 81);
    text[81] = '\0';
    keybook_rule rule = sample();
    rule.service = text;
    CHECK(test, !sample_ok(&rule));
    rule = sample();
    rule.title = text;
    CHECK(test, !sample_ok(&rule));
    rule = sample();
    rule.hint = NULL;
    CHECK(test, !sample_ok(&rule));
    text[80] = '\0';
    rule.hint = text;
    CHECK(test, sample_ok(&rule));
}

CTEST_SUITE("keybook_rules",
    {"a_sound_table_is_accepted", t_a_sound_table_is_accepted},
    {"a_repeated_number_or_name_is_refused", t_a_repeated_number_or_name_is_refused},
    {"32_rows_fit_and_33_are_refused", t_32_rows_fit_and_33_are_refused},
    {"numbers_forms_accounts_and_names_have_limits", t_numbers_forms_accounts_and_names_have_limits},
    {"a_host_follows_the_credentials_file_rule", t_a_host_follows_the_credentials_file_rule},
    {"four_hosts_fit_and_five_or_a_repeat_are_refused", t_four_hosts_fit_and_five_or_a_repeat_are_refused},
    {"display_texts_hold_80_bytes", t_display_texts_hold_80_bytes})
