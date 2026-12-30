#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/secrets/tests/secrets_book_kit.h"

enum { TWIN_TEST = 1, TWIN_LIVE = 2, TWIN_STAFF = 3, TWIN_CODE = 4 };

static const char bot_one[] = "123456:fakefakefakefakefakefakefakefake01";
static const char bot_one_again[] = "123456:fakefakefakefakefakefakefakefake02";
static const char bot_two[] = "1234567:fakefakefakefakefakefakefakefake03";

static const char bot_three[] = "12345678:fakefakefakefakefakefakefakefake04";

static const keybook_rule twin_rules[] = {
    {TWIN_TEST, 1, KEYBOOK_FORM_BOT_TOKEN, KEYBOOK_ACCOUNT_TEST, "BOT_TEST", {"api.example.com", NULL, NULL, NULL}, "Bot", "Token", "paste"},
    {TWIN_LIVE, 1, KEYBOOK_FORM_BOT_TOKEN, KEYBOOK_ACCOUNT_LIVE, "BOT_LIVE", {"api.example.com", NULL, NULL, NULL}, "Bot", "Token", "paste"},
    {TWIN_STAFF, 1, KEYBOOK_FORM_BOT_TOKEN, KEYBOOK_ACCOUNT_STAFF, "BOT_STAFF", {"api.example.com", NULL, NULL, NULL}, "Bot", "Token", "paste"},
    {TWIN_CODE, 1, KEYBOOK_FORM_LONG_KEY, KEYBOOK_ACCOUNT_LIVE, "LONG_CODE", {"api.example.com", NULL, NULL, NULL}, "Code", "Key", "paste"},
};

static const char twin_file[] = "BOT_LIVE=123456:fakefakefakefakefakefakefakefake01\nBOT_LIVE_HOSTS=api.example.com\n"
                                "BOT_STAFF=123456:fakefakefakefakefakefakefakefake02\nBOT_STAFF_HOSTS=api.example.com\n";
static const char twin_three[] = "BOT_LIVE=123456:fakefakefakefakefakefakefakefake01\nBOT_LIVE_HOSTS=api.example.com\n"
                                 "BOT_TEST=123456:fakefakefakefakefakefakefakefake02\nBOT_TEST_HOSTS=api.example.com\n"
                                 "BOT_STAFF=123456:fakefakefakefakefakefakefakefake05\nBOT_STAFF_HOSTS=api.example.com\n";
static const char twin_host[] = "api.example.com";

static core_str_t twin_given(const char *name) {
    return secrets_for_host(kit_store(), core_str_from_cstr(name), core_str_from_cstr(twin_host));
}

static uint32_t twin_known(const char *value) {
    uint32_t found = 0;
    for (uint16_t position = 0; position < SECRETS_KEYS; position++) {
        if (core_str_eq(secrets_for_host_at(kit_store(), core_str_from_cstr(twin_host), position), core_str_from_cstr(value))) found++;
    }
    return found;
}

static bool twin_open(const char *credentials) {
    secrets_keys_config config = book_kit_config();
    config.rules = twin_rules;
    config.rule_count = sizeof twin_rules / sizeof twin_rules[0];
    if (!book_kit_disk_clear() || kit_load(credentials) != SECRETS_OK || !kit_reset_why(KIT_WHY_BYTES)) return false;
    return secrets_keys_open(kit_store(), &config, kit_why()) == SECRETS_OK;
}

static void t_secrets_the_staff_bot_is_a_bot_of_its_own(ctest_t *test) {
    CHECK(test, twin_open("NOTHING=fake\n"));
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_LIVE, bot_one), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_STAFF, bot_one), SECRETS_KEY_E_TWIN);
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_STAFF, bot_one_again), SECRETS_KEY_E_TWIN);
    CHECK(test, book_kit_row("BOT_STAFF") == NULL && book_kit_scratch_zero());
    CHECK(test, !kit_store_holds(bot_one_again));
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_STAFF, bot_two), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_TEST, bot_two), SECRETS_KEY_E_TWIN);
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_TEST, bot_three), SECRETS_KEY_OK);
}

static void t_secrets_the_test_bot_is_not_the_live_bot(ctest_t *test) {
    CHECK(test, twin_open("NOTHING=fake\n"));
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_LIVE, bot_one), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_TEST, bot_one_again), SECRETS_KEY_E_TWIN);
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_TEST, bot_two), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_LIVE, bot_two), SECRETS_KEY_E_TWIN);
    CHECK(test, core_str_eq(twin_given("BOT_LIVE"), core_str_from_cstr(bot_one)));
    CHECK(test, core_str_eq(twin_given("BOT_TEST"), core_str_from_cstr(bot_two)));
}

static void t_secrets_equal_bots_in_the_file_leave_the_live_one(ctest_t *test) {
    CHECK(test, twin_open(twin_three));
    CHECK(test, core_str_eq(twin_given("BOT_LIVE"), core_str_from_cstr(bot_one)));
    CHECK_EQ_U64(test, twin_given("BOT_TEST").len, 0u);
    CHECK_EQ_U64(test, twin_given("BOT_STAFF").len, 0u);
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_LIVE, bot_two), SECRETS_KEY_OK);
    CHECK_EQ_U64(test, twin_given("BOT_TEST").len, sizeof bot_one_again - 1u);
    CHECK_EQ_U64(test, twin_given("BOT_STAFF").len, 0u);
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_STAFF, bot_three), SECRETS_KEY_OK);
    CHECK(test, core_str_eq(twin_given("BOT_STAFF"), core_str_from_cstr(bot_three)));
}

static void t_secrets_a_previous_value_cannot_bring_the_twin_back(ctest_t *test) {
    CHECK(test, twin_open("NOTHING=fake\n"));
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_STAFF, bot_one), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_STAFF, bot_two), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_LIVE, bot_one), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_BACK, TWIN_STAFF, ""), SECRETS_KEY_E_TWIN);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_REMOVE, TWIN_LIVE, ""), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_BACK, TWIN_STAFF, ""), SECRETS_KEY_OK);
}

static void t_secrets_a_key_in_the_file_counts_too(ctest_t *test) {
    CHECK(test, twin_open("BOT_LIVE=123456:fakefakefakefakefakefakefakefake01\nBOT_LIVE_HOSTS=api.example.com\n"));
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_STAFF, bot_one), SECRETS_KEY_E_TWIN);
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_LIVE, bot_two), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_STAFF, bot_one), SECRETS_KEY_OK);
}

static void t_secrets_other_forms_are_not_compared(ctest_t *test) {
    CHECK(test, twin_open("NOTHING=fake\n"));
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_CODE, bot_one), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_STAFF, bot_one), SECRETS_KEY_OK);
}

static void t_secrets_two_equal_bots_in_the_file_silence_the_staff_bot(ctest_t *test) {
    CHECK(test, twin_open(twin_file));
    CHECK_EQ_U64(test, twin_given("BOT_STAFF").len, 0u);
    CHECK(test, core_str_eq(twin_given("BOT_LIVE"), core_str_from_cstr(bot_one)));
    CHECK_EQ_U64(test, twin_known(bot_one_again), 1u);
    CHECK_EQ_U64(test, twin_known(bot_one), 1u);
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_STAFF, bot_two), SECRETS_KEY_OK);
    CHECK(test, core_str_eq(twin_given("BOT_STAFF"), core_str_from_cstr(bot_two)));
}

static void t_secrets_without_a_key_page_the_rules_still_count(ctest_t *test) {
    CHECK(test, kit_load(twin_file) == SECRETS_OK);
    CHECK_EQ_U64(test, twin_given("BOT_STAFF").len, sizeof bot_one_again - 1u);
    secrets_keys_apart(kit_store(), twin_rules, sizeof twin_rules / sizeof twin_rules[0]);
    CHECK_EQ_U64(test, twin_given("BOT_STAFF").len, 0u);
    CHECK(test, core_str_eq(twin_given("BOT_LIVE"), core_str_from_cstr(bot_one)));
    CHECK_EQ_U64(test, twin_known(bot_one_again), 1u);
    CHECK(test, kit_load("BOT_LIVE=123456:fakefakefakefakefakefakefakefake01\nBOT_LIVE_HOSTS=api.example.com\n"
                         "BOT_STAFF=1234567:fakefakefakefakefakefakefakefake03\nBOT_STAFF_HOSTS=api.example.com\n") == SECRETS_OK);
    secrets_keys_apart(kit_store(), twin_rules, sizeof twin_rules / sizeof twin_rules[0]);
    CHECK(test, core_str_eq(twin_given("BOT_STAFF"), core_str_from_cstr(bot_two)));
    secrets_keys_apart(NULL, twin_rules, 1u);
}

static void t_secrets_a_table_with_one_number_twice_is_no_table(ctest_t *test) {
    static const keybook_rule twice[] = {twin_rules[1], twin_rules[2], twin_rules[2]};
    CHECK(test, kit_load(twin_file) == SECRETS_OK);
    secrets_keys_apart(kit_store(), twice, sizeof twice / sizeof twice[0]);
    CHECK_EQ_U64(test, twin_given("BOT_STAFF").len, sizeof bot_one_again - 1u);
}

static void t_secrets_a_removed_key_cannot_bring_the_twin_of_the_file_back(ctest_t *test) {
    CHECK(test, twin_open(twin_file));
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_LIVE, bot_two), SECRETS_KEY_OK);
    CHECK(test, core_str_eq(twin_given("BOT_STAFF"), core_str_from_cstr(bot_one_again)));
    CHECK_EQ_I64(test, secrets_book_kit_set(TWIN_TEST, bot_three), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_REMOVE, TWIN_LIVE, ""), SECRETS_KEY_OK);
    CHECK_EQ_U64(test, twin_given("BOT_LIVE").len, 0u);
    CHECK(test, core_str_eq(twin_given("BOT_STAFF"), core_str_from_cstr(bot_one_again)));
}

static bool twin_yields(const char *name, const char *value, const char *beside, const char *other) {
    const secrets_held key = {.name = core_str_from_cstr(name), .value = core_str_from_cstr(value)};
    const secrets_held held = {.name = core_str_from_cstr(beside), .value = core_str_from_cstr(other)};
    return secrets_bot_yields(kit_store(), &key, &held);
}

static void t_secrets_a_key_from_elsewhere_yields_to_the_first_account(ctest_t *test) {
    CHECK(test, kit_load("BOT_TEST=1234567:fakefakefakefakefakefakefakefake03\nBOT_TEST_HOSTS=api.example.com\n") == SECRETS_OK);
    CHECK(test, !twin_yields("BOT_TEST", bot_one, "BOT_LIVE", bot_one_again));
    secrets_keys_apart(kit_store(), twin_rules, sizeof twin_rules / sizeof twin_rules[0]);
    CHECK(test, twin_yields("BOT_TEST", bot_one, "BOT_LIVE", bot_one_again));
    CHECK(test, twin_yields("BOT_STAFF", bot_one, "BOT_TEST", bot_one));
    CHECK(test, twin_yields("BOT_STAFF", bot_two, NULL, NULL));
}

static void t_secrets_a_key_from_elsewhere_stands_before_the_others(ctest_t *test) {
    CHECK(test, kit_load("NOTHING=fake\n") == SECRETS_OK);
    secrets_keys_apart(kit_store(), twin_rules, sizeof twin_rules / sizeof twin_rules[0]);
    CHECK(test, !twin_yields("BOT_LIVE", bot_one, "BOT_TEST", bot_one));
    CHECK(test, !twin_yields("BOT_TEST", bot_one, "BOT_STAFF", bot_one));
    CHECK(test, !twin_yields("BOT_TEST", bot_one, "BOT_LIVE", bot_three));
    CHECK(test, !twin_yields("BOT_TEST", bot_one, "LONG_CODE", bot_one));
    CHECK(test, !twin_yields("BOT_TEST", "", "BOT_LIVE", ""));
    CHECK(test, !twin_yields("NO_SUCH_NAME", bot_one, "BOT_LIVE", bot_one));
}

static bool twin_beside(const char *name, uint16_t position, uint32_t number) {
    const keybook_rule *rule = secrets_bot_beside(kit_store(), core_str_from_cstr(name), position);
    return number == 0 ? rule == NULL : rule != NULL && rule->number == number;
}

static bool twin_two_beside(const char *name, uint32_t first, uint32_t second) {
    return twin_beside(name, 0, first) && twin_beside(name, 1, second) && twin_beside(name, 2, 0);
}

static void t_secrets_the_bots_beside_a_bot_are_those_that_come_first(ctest_t *test) {
    CHECK(test, kit_load("NOTHING=fake\n") == SECRETS_OK);
    CHECK(test, twin_beside("BOT_TEST", 0, 0));
    secrets_keys_apart(kit_store(), twin_rules, sizeof twin_rules / sizeof twin_rules[0]);
    CHECK(test, twin_beside("BOT_LIVE", 0, 0));
    CHECK(test, twin_beside("BOT_TEST", 0, TWIN_LIVE) && twin_beside("BOT_TEST", 1, 0));
    CHECK(test, twin_two_beside("BOT_STAFF", TWIN_TEST, TWIN_LIVE));
    CHECK(test, twin_beside("LONG_CODE", 0, 0) && twin_beside("NO_SUCH_NAME", 0, 0));
    CHECK(test, secrets_bot_beside(NULL, core_str_from_cstr("BOT_TEST"), 0) == NULL);
}

CTEST_SUITE("secrets_twin",
            {"the_staff_bot_is_a_bot_of_its_own", t_secrets_the_staff_bot_is_a_bot_of_its_own},
            {"the_test_bot_is_not_the_live_bot", t_secrets_the_test_bot_is_not_the_live_bot},
            {"equal_bots_in_the_file_leave_the_live_one", t_secrets_equal_bots_in_the_file_leave_the_live_one},
            {"a_previous_value_cannot_bring_the_twin_back", t_secrets_a_previous_value_cannot_bring_the_twin_back},
            {"a_key_in_the_file_counts_too", t_secrets_a_key_in_the_file_counts_too},
            {"other_forms_are_not_compared", t_secrets_other_forms_are_not_compared},
            {"two_equal_bots_in_the_file_silence_the_staff_bot", t_secrets_two_equal_bots_in_the_file_silence_the_staff_bot},
            {"without_a_key_page_the_rules_still_count", t_secrets_without_a_key_page_the_rules_still_count},
            {"a_table_with_one_number_twice_is_no_table", t_secrets_a_table_with_one_number_twice_is_no_table},
            {"a_removed_key_cannot_bring_the_twin_of_the_file_back", t_secrets_a_removed_key_cannot_bring_the_twin_of_the_file_back},
            {"a_key_from_elsewhere_yields_to_the_first_account", t_secrets_a_key_from_elsewhere_yields_to_the_first_account},
            {"a_key_from_elsewhere_stands_before_the_others", t_secrets_a_key_from_elsewhere_stands_before_the_others},
            {"the_bots_beside_a_bot_are_those_that_come_first", t_secrets_the_bots_beside_a_bot_are_those_that_come_first})
