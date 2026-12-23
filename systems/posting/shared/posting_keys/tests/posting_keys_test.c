#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"

typedef struct posting_keys_expected {
    uint32_t number;
    uint32_t account;
    const char *name;
    const char *host;
} posting_keys_expected;

static const posting_keys_expected expected_rows[] = {
    {1, 1, "TELEGRAM_BOT_TOKEN_TEST", "api.telegram.org"},
    {2, 2, "TELEGRAM_BOT_TOKEN", "api.telegram.org"},
    {3, 3, "TELEGRAM_STAFF_BOT_TOKEN", "api.telegram.org"},
};

static void t_posting_keys_pin_number_name_account_and_host(ctest_t *test) {
    CHECK_EQ_U64(test, POSTING_KEYS_ROWS, 3);
    CHECK_EQ_U64(test, sizeof expected_rows / sizeof expected_rows[0], 3);
    for (size_t index = 0; index < 3u; index++) {
        const keybook_rule *rule = &posting_keys_rules[index];
        CHECK_EQ_U64(test, rule->number, expected_rows[index].number);
        CHECK_EQ_U64(test, rule->account, expected_rows[index].account);
        CHECK_EQ_STR(test, rule->name, expected_rows[index].name);
        CHECK_EQ_U64(test, rule->host_count, 1);
        CHECK_EQ_STR(test, rule->hosts[0], expected_rows[index].host);
        CHECK(test, rule->hosts[1] == NULL);
        CHECK_EQ_U64(test, rule->form, 1);
    }
}

static void t_posting_keys_pin_the_texts_people_see(ctest_t *test) {
    CHECK_EQ_STR(test, posting_keys_rules[0].service, "Telegram");
    CHECK_EQ_STR(test, posting_keys_rules[0].title, "Bot token");
    CHECK_EQ_STR(test, posting_keys_rules[0].hint, "From @BotFather, for the test bot");
    CHECK_EQ_STR(test, posting_keys_rules[1].service, "Telegram");
    CHECK_EQ_STR(test, posting_keys_rules[1].title, "Bot token");
    CHECK_EQ_STR(test, posting_keys_rules[1].hint, "From @BotFather, for the live bot");
    CHECK_EQ_STR(test, posting_keys_rules[2].service, "Telegram");
    CHECK_EQ_STR(test, posting_keys_rules[2].title, "Bot token");
    CHECK_EQ_STR(test, posting_keys_rules[2].hint, "From @BotFather, a bot of its own for the staff group");
}

static void t_posting_keys_are_accepted_by_the_key_book(ctest_t *test) {
    CHECK(test, keybook_rules_ok(posting_keys_rules, POSTING_KEYS_ROWS));
}

static void t_posting_keys_find_a_row_by_its_number_only(ctest_t *test) {
    CHECK(test, posting_keys_rule(1) == &posting_keys_rules[0]);
    CHECK(test, posting_keys_rule(2) == &posting_keys_rules[1]);
    CHECK(test, posting_keys_rule(0) == NULL);
    CHECK(test, posting_keys_rule(3) == &posting_keys_rules[2]);
    CHECK(test, posting_keys_rule(4) == NULL);
    CHECK(test, posting_keys_rule(UINT32_MAX) == NULL);
}

CTEST_SUITE("posting_keys",
            {"pin_number_name_account_and_host", t_posting_keys_pin_number_name_account_and_host},
            {"pin_the_texts_people_see", t_posting_keys_pin_the_texts_people_see},
            {"are_accepted_by_the_key_book", t_posting_keys_are_accepted_by_the_key_book},
            {"find_a_row_by_its_number_only", t_posting_keys_find_a_row_by_its_number_only})
