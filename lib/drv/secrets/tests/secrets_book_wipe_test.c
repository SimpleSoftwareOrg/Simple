#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/secrets/tests/secrets_book_kit.h"

static const char first[] = "fake-wipe-first-11";
static const char second[] = "fake-wipe-second-22";
static const char third[] = "fake-wipe-third-33";

static size_t held_in(const keybook_slot *slot, const char *value) {
    return core_str_eq((core_str_t){slot->bytes, slot->stamp.len}, secrets_kit_view(value));
}

static bool held_as(const char *value, size_t current, size_t previous) {
    const keybook_row *row = book_kit_row("ALPHA_TOKEN");
    if (row == NULL || held_in(&row->current, value) != current || held_in(&row->previous, value) != previous) {
        return false;
    }
    return book_kit_count(value) == current + previous;
}

static void check_values(ctest_t *test, const char *current, const char *previous) {
    static const char *const values[] = {first, second, third};
    for (size_t index = 0; index < sizeof values / sizeof values[0]; index++) {
        CHECK(test, held_as(values[index], values[index] == current, values[index] == previous));
    }
    CHECK(test, book_kit_scratch_zero());
}

static void t_after_each_change_an_old_value_is_only_the_previous_one(ctest_t *test) {
    CHECK(test, book_kit_fresh());
    CHECK_EQ_I64(test, secrets_book_kit_set(7, first), SECRETS_KEY_OK);
    check_values(test, first, NULL);
    CHECK_EQ_I64(test, secrets_book_kit_set(7, second), SECRETS_KEY_OK);
    check_values(test, second, first);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_RENEW, 7, third), SECRETS_KEY_OK);
    check_values(test, third, second);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_BACK, 7, ""), SECRETS_KEY_OK);
    check_values(test, second, third);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_REMOVE, 7, ""), SECRETS_KEY_OK);
    check_values(test, NULL, NULL);
}

static void check_refused(ctest_t *test, secrets_key_rc got, secrets_key_rc want) {
    CHECK_EQ_I64(test, got, want);
    check_values(test, second, first);
    CHECK(test, !kit_store_holds("wipe-third"));
}

static void t_after_each_refusal_the_refused_value_is_nowhere(ctest_t *test) {
    CHECK(test, book_kit_fresh());
    CHECK_EQ_I64(test, secrets_book_kit_set(7, first), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(7, second), SECRETS_KEY_OK);
    check_refused(test, secrets_book_kit_set(7, second), SECRETS_KEY_E_SAME);
    check_refused(test, secrets_book_kit_set(1, third), SECRETS_KEY_E_RULE);
    check_refused(test, secrets_book_kit_set(2, third), SECRETS_KEY_E_FORM);
    check_refused(test, secrets_book_kit_apply(SECRETS_KEY_RENEW, 4, third), SECRETS_KEY_E_ABSENT);
    check_refused(test, secrets_book_kit_apply(SECRETS_KEY_BACK, 4, ""), SECRETS_KEY_E_ABSENT);
    check_refused(test, secrets_book_kit_apply(SECRETS_KEY_BACK, 7, third), SECRETS_KEY_E_ARG);
    CHECK(test, simfs_fault(book_kit_disk(), &(simfs_fault_t){SIMFS_FAULT_RENAME_IO, 1}));
    check_refused(test, secrets_book_kit_set(7, third), SECRETS_KEY_E_FILE);
}

static void t_an_open_and_a_reopen_leave_no_file_bytes(ctest_t *test) {
    CHECK(test, book_kit_fresh());
    CHECK_EQ_I64(test, secrets_book_kit_set(7, first), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, book_kit_reopen(), SECRETS_OK);
    check_values(test, first, NULL);
}

static void t_a_load_and_a_forget_wipe_the_book(ctest_t *test) {
    CHECK(test, book_kit_fresh());
    CHECK_EQ_I64(test, secrets_book_kit_set(7, first), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, kit_load(book_kit_credentials), SECRETS_OK);
    CHECK(test, !kit_store_holds(first));
    CHECK_EQ_I64(test, book_kit_reopen(), SECRETS_OK);
    CHECK(test, kit_store_holds(first));
    CHECK_EQ_I64(test, kit_load_named(secrets_kit_view("missing")), SECRETS_E_UNREAD);
    CHECK(test, kit_store_zero());
    CHECK_EQ_I64(test, book_kit_reopen(), SECRETS_OK);
    secrets_forget(kit_store());
    CHECK(test, kit_store_zero());
}

CTEST_SUITE("secrets_book_wipe",
            {"after_each_change_an_old_value_is_only_the_previous_one", t_after_each_change_an_old_value_is_only_the_previous_one},
            {"after_each_refusal_the_refused_value_is_nowhere", t_after_each_refusal_the_refused_value_is_nowhere},
            {"an_open_and_a_reopen_leave_no_file_bytes", t_an_open_and_a_reopen_leave_no_file_bytes},
            {"a_load_and_a_forget_wipe_the_book", t_a_load_and_a_forget_wipe_the_book})
