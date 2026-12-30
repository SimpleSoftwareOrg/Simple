#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/secrets/tests/secrets_book_kit.h"

static const char api[] = "api.example.com";

static void t_one_name_goes_from_the_file_to_the_book_back_and_removed(ctest_t *test) {
    CHECK(test, book_kit_fresh());
    CHECK(test, kit_is(kit_for_host("ALPHA_TOKEN", api), "fake-file-alpha-0001"));
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-first"), SECRETS_KEY_OK);
    CHECK(test, kit_is(kit_for_host("ALPHA_TOKEN", api), "fake-book-alpha-first"));
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-second"), SECRETS_KEY_OK);
    CHECK(test, kit_is(kit_for_host("ALPHA_TOKEN", api), "fake-book-alpha-second"));
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_BACK, 7, ""), SECRETS_KEY_OK);
    CHECK(test, kit_is(kit_for_host("ALPHA_TOKEN", api), "fake-book-alpha-first"));
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_REMOVE, 7, ""), SECRETS_KEY_OK);
    CHECK(test, kit_empty(kit_for_host("ALPHA_TOKEN", api)) && kit_empty(kit_local("ALPHA_TOKEN")));
    CHECK_EQ_I64(test, book_kit_reopen(), SECRETS_OK);
    CHECK(test, kit_empty(kit_for_host("ALPHA_TOKEN", api)) && kit_empty(kit_for_host("ALPHA_TOKEN", "old.example")));
}

static void t_a_book_value_goes_only_to_the_hosts_of_its_rule(ctest_t *test) {
    CHECK(test, book_kit_fresh());
    CHECK(test, kit_is(kit_for_host("ALPHA_TOKEN", "old.example"), "fake-file-alpha-0001"));
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-first"), SECRETS_KEY_OK);
    CHECK(test, kit_is(kit_for_host("ALPHA_TOKEN", "UP.Example.com"), "fake-book-alpha-first"));
    CHECK(test, kit_empty(kit_for_host("ALPHA_TOKEN", "old.example")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_TOKEN", "x.api.example.com")) && kit_empty(kit_for_host("ALPHA_TOKEN", "")));
    CHECK(test, kit_empty(kit_for_host("ALPHA_TOKEN", "api.example.com.")) && kit_empty(kit_local("ALPHA_TOKEN")));
}

static void t_a_rule_without_a_host_answers_locally_only(ctest_t *test) {
    CHECK(test, book_kit_fresh());
    CHECK(test, kit_is(kit_local("HOOK_SECRET"), "fake-file-hook-0002"));
    CHECK_EQ_I64(test, secrets_book_kit_set(9, "fake-book-hook"), SECRETS_KEY_OK);
    CHECK(test, kit_is(kit_local("HOOK_SECRET"), "fake-book-hook") && kit_empty(kit_for_host("HOOK_SECRET", api)));
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_REMOVE, 9, ""), SECRETS_KEY_OK);
    CHECK(test, kit_empty(kit_local("HOOK_SECRET")));
    CHECK(test, kit_is(kit_for_host("OTHER_KEY", api), "fake-file-other-0003"));
}

static void t_a_name_without_a_rule_is_kept_and_never_given(ctest_t *test) {
    secrets_keys_config config = book_kit_config();
    CHECK(test, book_kit_fresh());
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-first"), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(4, "fake-book-gamma-first"), SECRETS_KEY_OK);
    config.rules += 1;
    config.rule_count = 2;
    CHECK_EQ_I64(test, secrets_keys_open(kit_store(), &config, kit_why()), SECRETS_OK);
    CHECK(test, kit_is(kit_for_host("ALPHA_TOKEN", api), "fake-file-alpha-0001"));
    CHECK(test, kit_empty(kit_for_host("GAMMA_KEY", "pay.example.net")) && kit_empty(secrets_kit_walk("pay.example.net", 0)));
    CHECK_EQ_I64(test, secrets_book_kit_set(2, "123456789"), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, book_kit_reopen(), SECRETS_OK);
    CHECK(test, kit_is(kit_for_host("GAMMA_KEY", "pay.example.net"), "fake-book-gamma-first"));
}

static void t_without_an_open_the_library_behaves_as_before(ctest_t *test) {
    keybook_fact facts;
    CHECK(test, book_kit_fresh());
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-first"), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, kit_load(book_kit_credentials), SECRETS_OK);
    CHECK(test, kit_is(kit_for_host("ALPHA_TOKEN", api), "fake-file-alpha-0001"));
    CHECK(test, kit_is(kit_local("HOOK_SECRET"), "fake-file-hook-0002") && !kit_store_holds("fake-book-alpha-first"));
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-other"), SECRETS_KEY_E_ARG);
    CHECK_EQ_I64(test, secrets_key_facts(kit_store(), 7, &facts), SECRETS_KEY_E_ARG);
}

static void t_facts_tell_who_and_when_and_never_a_value(ctest_t *test) {
    keybook_fact facts;
    CHECK(test, book_kit_fresh());
    CHECK_EQ_I64(test, secrets_key_facts(kit_store(), 7, &facts), SECRETS_KEY_E_ABSENT);
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-first"), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-second"), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_key_facts(kit_store(), 7, &facts), SECRETS_KEY_OK);
    CHECK(test, facts.set && facts.has_previous && facts.change == 2 && facts.source == 1);
    CHECK(test, facts.person == 6 && facts.seconds == 1700000000);
    CHECK_EQ_U64(test, book_kit_facts()->change, 2);
    CHECK_EQ_MEM(test, book_kit_facts()->fingerprint, 8, facts.fingerprint, 8);
}

static void t_facts_tell_a_removed_key_from_one_never_set(ctest_t *test) {
    keybook_fact facts;
    CHECK(test, book_kit_fresh());
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-first"), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_REMOVE, 7, ""), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_key_facts(kit_store(), 7, &facts), SECRETS_KEY_OK);
    CHECK(test, !facts.set && !facts.has_previous && facts.change == 2 && facts.person == 6);
    CHECK_EQ_I64(test, secrets_key_facts(kit_store(), 4, &facts), SECRETS_KEY_E_ABSENT);
    CHECK(test, facts.change == 0 && facts.person == 0);
    CHECK_EQ_I64(test, secrets_key_facts(kit_store(), 5, &facts), SECRETS_KEY_E_RULE);
    CHECK_EQ_I64(test, secrets_key_facts(kit_store(), 7, NULL), SECRETS_KEY_E_ARG);
    CHECK_EQ_I64(test, secrets_key_facts(NULL, 7, &facts), SECRETS_KEY_E_ARG);
}

static void t_a_renewal_needs_a_key_that_is_set(ctest_t *test) {
    CHECK(test, book_kit_fresh());
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_RENEW, 4, "fake-renewed-gamma-1"), SECRETS_KEY_E_ABSENT);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_RENEW, 7, "fake-renewed-alpha-1"), SECRETS_KEY_OK);
    CHECK(test, kit_is(kit_for_host("ALPHA_TOKEN", api), "fake-renewed-alpha-1"));
    CHECK_EQ_U64(test, book_kit_facts()->source, 2);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_RENEW, 7, "fake-renewed-alpha-2"), SECRETS_KEY_OK);
    CHECK(test, book_kit_facts()->has_previous);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_REMOVE, 7, ""), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_RENEW, 7, "fake-renewed-alpha-3"), SECRETS_KEY_E_ABSENT);
    CHECK(test, kit_empty(kit_for_host("ALPHA_TOKEN", api)));
}

static void t_each_refusal_has_its_own_result(ctest_t *test) {
    CHECK(test, book_kit_fresh());
    CHECK_EQ_I64(test, secrets_book_kit_set(5, "fake-book-alpha-first"), SECRETS_KEY_E_RULE);
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "too-short"), SECRETS_KEY_E_FORM);
    CHECK_EQ_I64(test, secrets_book_kit_set(7, ""), SECRETS_KEY_E_FORM);
    CHECK_EQ_I64(test, secrets_book_kit_set(2, "12a"), SECRETS_KEY_E_FORM);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_BACK, 7, ""), SECRETS_KEY_E_ABSENT);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_REMOVE, 7, ""), SECRETS_KEY_E_ABSENT);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_REMOVE, 7, "fake-book-alpha-first"), SECRETS_KEY_E_ARG);
    CHECK_EQ_I64(test, secrets_book_kit_apply((secrets_key_kind)0, 7, ""), SECRETS_KEY_E_ARG);
    CHECK_EQ_I64(test, secrets_book_kit_apply((secrets_key_kind)5, 7, "fake-book-alpha-first"), SECRETS_KEY_E_ARG);
    CHECK(test, book_kit_disk_empty());
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-first"), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-first"), SECRETS_KEY_E_SAME);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_BACK, 7, ""), SECRETS_KEY_E_ABSENT);
    CHECK_EQ_U64(test, book_kit_facts()->change, 0);
    CHECK_EQ_U64(test, kit_store()->keys.book.changes, 1);
}

static void t_bad_arguments_change_nothing(ctest_t *test) {
    keybook_fact facts;
    secrets_change change = {SECRETS_KEY_SET, 7, {NULL, 20}, 6, 1};
    CHECK(test, book_kit_fresh());
    CHECK_EQ_I64(test, secrets_key_change(kit_store(), &change, &facts), SECRETS_KEY_E_ARG);
    change.value = kit_for_host("ALPHA_TOKEN", api);
    CHECK_EQ_I64(test, secrets_key_change(kit_store(), &change, &facts), SECRETS_KEY_E_ARG);
    change.value = secrets_kit_view("fake-book-alpha-first");
    CHECK_EQ_I64(test, secrets_key_change(kit_store(), &change, NULL), SECRETS_KEY_E_ARG);
    CHECK_EQ_I64(test, secrets_key_change(NULL, &change, &facts), SECRETS_KEY_E_ARG);
    CHECK_EQ_I64(test, secrets_key_change(kit_store(), NULL, &facts), SECRETS_KEY_E_ARG);
    CHECK(test, book_kit_disk_empty() && kit_is(kit_for_host("ALPHA_TOKEN", api), "fake-file-alpha-0001"));
}

static void t_an_open_with_bad_arguments_closes_the_book(ctest_t *test) {
    secrets_keys_config good;
    secrets_keys_config bad;
    CHECK(test, book_kit_fresh());
    CHECK_EQ_I64(test, secrets_book_kit_set(7, "fake-book-alpha-first"), SECRETS_KEY_OK);
    good = book_kit_config();
    CHECK_EQ_I64(test, secrets_keys_open(NULL, &good, kit_why()), SECRETS_E_ARG);
    CHECK_EQ_I64(test, secrets_keys_open(kit_store(), NULL, kit_why()), SECRETS_E_ARG);
    CHECK(test, kit_is(kit_for_host("ALPHA_TOKEN", api), "fake-file-alpha-0001") && !kit_store_holds("fake-book-alpha-first"));
    CHECK_EQ_I64(test, secrets_keys_open(kit_store(), &good, NULL), SECRETS_E_ARG);
    bad = good;
    bad.rules = NULL;
    CHECK_EQ_I64(test, secrets_keys_open(kit_store(), &bad, kit_why()), SECRETS_E_ARG);
    bad = good;
    bad.dir.ops = NULL;
    CHECK_EQ_I64(test, secrets_keys_open(kit_store(), &bad, kit_why()), SECRETS_E_ARG);
    bad = good;
    bad.random.ops = NULL;
    CHECK_EQ_I64(test, secrets_keys_open(kit_store(), &bad, kit_why()), SECRETS_E_ARG);
    bad = good;
    bad.file.len = 0;
    CHECK_EQ_I64(test, secrets_keys_open(kit_store(), &bad, kit_why()), SECRETS_E_ARG);
}

CTEST_SUITE("secrets_book",
            {"one_name_goes_from_the_file_to_the_book_back_and_removed", t_one_name_goes_from_the_file_to_the_book_back_and_removed},
            {"a_book_value_goes_only_to_the_hosts_of_its_rule", t_a_book_value_goes_only_to_the_hosts_of_its_rule},
            {"a_rule_without_a_host_answers_locally_only", t_a_rule_without_a_host_answers_locally_only},
            {"a_name_without_a_rule_is_kept_and_never_given", t_a_name_without_a_rule_is_kept_and_never_given},
            {"without_an_open_the_library_behaves_as_before", t_without_an_open_the_library_behaves_as_before},
            {"facts_tell_who_and_when_and_never_a_value", t_facts_tell_who_and_when_and_never_a_value},
            {"facts_tell_a_removed_key_from_one_never_set", t_facts_tell_a_removed_key_from_one_never_set},
            {"a_renewal_needs_a_key_that_is_set", t_a_renewal_needs_a_key_that_is_set},
            {"each_refusal_has_its_own_result", t_each_refusal_has_its_own_result},
            {"bad_arguments_change_nothing", t_bad_arguments_change_nothing},
            {"an_open_with_bad_arguments_closes_the_book", t_an_open_with_bad_arguments_closes_the_book})
