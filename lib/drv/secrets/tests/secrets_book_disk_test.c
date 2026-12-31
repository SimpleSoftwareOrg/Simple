#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/secrets/tests/secrets_book_kit.h"
#include "lib/sim/simrng/simrng.h"

typedef struct book_disk_fault {
    simfs_fault_t fault;
    bool lands;
    secrets_key_rc told;
} book_disk_fault;

static const book_disk_fault faults[] = {
    {{SIMFS_FAULT_NO_SPACE, 1}, false, SECRETS_KEY_E_FILE},
    {{SIMFS_FAULT_FSYNC_IO, 1}, false, SECRETS_KEY_E_FILE},
    {{SIMFS_FAULT_FSYNC_IO, 2}, false, SECRETS_KEY_E_FILE},
    {{SIMFS_FAULT_RENAME_IO, 1}, false, SECRETS_KEY_E_FILE},
    {{SIMFS_FAULT_CRASH, 1}, false, SECRETS_KEY_E_FILE},
    {{SIMFS_FAULT_CRASH, 2}, false, SECRETS_KEY_E_FILE},
    {{SIMFS_FAULT_CRASH, 3}, false, SECRETS_KEY_E_FILE},
    {{SIMFS_FAULT_CRASH, 4}, true, SECRETS_KEY_OK},
    {{SIMFS_FAULT_DIE, 1}, false, SECRETS_KEY_E_UNSURE},
    {{SIMFS_FAULT_DIE, 2}, false, SECRETS_KEY_E_UNSURE},
    {{SIMFS_FAULT_DIE, 3}, false, SECRETS_KEY_E_UNSURE},
    {{SIMFS_FAULT_DIE, 4}, true, SECRETS_KEY_E_UNSURE},
};

enum { FAULT_COUNT = sizeof faults / sizeof faults[0] };

static const char api[] = "api.example.com";
static const char file_value[] = "fake-file-alpha-0001";
static const char old_value[] = "fake-book-alpha-first";
static const char new_value[] = "fake-book-alpha-second";

static uint8_t disk_bytes[KEYBOOK_FILE_BYTES + 1];
static uint8_t disk_later[KEYBOOK_FILE_BYTES];
static keybook disk_book;

static bool memory_is_the_disk(void) {
    if (!book_kit_disk_take(disk_later) || keybook_read(&disk_book, disk_later, sizeof disk_later) != KEYBOOK_OK) {
        return false;
    }
    return memcmp(&disk_book, &kit_store()->keys.book, sizeof disk_book) == 0;
}

static bool alpha_is(const char *value) { return kit_is(kit_for_host("ALPHA_TOKEN", api), value); }

static bool alpha_is_silent(void) { return kit_empty(kit_for_host("ALPHA_TOKEN", api)) && kit_empty(kit_for_host("ALPHA_TOKEN", "old.example")); }

static bool start_with(bool had_book) {
    if (!book_kit_fresh() || (had_book && secrets_book_kit_set(7, old_value) != SECRETS_KEY_OK)) {
        return false;
    }
    return secrets_kit_take("access_token", api, "fake-taken-api") == SECRETS_OK;
}

static void check_memory_is_unchanged(ctest_t *test, const char *before) {
    CHECK(test, alpha_is(before));
    CHECK(test, !kit_store_holds(new_value));
    CHECK(test, book_kit_scratch_zero());
    CHECK(test, kit_is(kit_taken("access_token", api), "fake-taken-api"));
    CHECK(test, !book_kit_facts()->set);
    CHECK_EQ_U64(test, book_kit_facts()->change, 0);
}

static void check_key_is_out_of_use(ctest_t *test, const char *before) {
    CHECK(test, kit_empty(kit_for_host("ALPHA_TOKEN", api)));
    CHECK_EQ_I64(test, kit_store()->keys.state, SECRETS_BOOK_UNSURE);
    CHECK_EQ_U64(test, book_kit_count(new_value), 0);
    CHECK(test, before == file_value || !kit_store_holds(before));
    CHECK(test, book_kit_scratch_zero());
    CHECK(test, kit_empty(kit_taken("access_token", api)));
    CHECK_EQ_U64(test, book_kit_facts()->change, 0);
    CHECK_EQ_I64(test, secrets_book_kit_set(2, "123456789"), SECRETS_KEY_E_FILE);
}

static void check_memory(ctest_t *test, const book_disk_fault *row, const char *before) {
    if (row->told == SECRETS_KEY_E_FILE) {
        check_memory_is_unchanged(test, before);
    }
    if (row->told == SECRETS_KEY_E_UNSURE) {
        check_key_is_out_of_use(test, before);
    }
    if (row->told == SECRETS_KEY_OK) {
        CHECK(test, alpha_is(new_value) && memory_is_the_disk() && book_kit_scratch_zero());
    }
}

static void check_disk_has(ctest_t *test, const char *value, bool has_book) {
    CHECK(test, simfs_revive(book_kit_disk()));
    CHECK_EQ_I64(test, book_kit_reopen(), SECRETS_OK);
    CHECK(test, alpha_is(value));
    CHECK(test, has_book ? memory_is_the_disk() : book_kit_disk_empty());
}

static void check_one_fault(ctest_t *test, const book_disk_fault *row, bool had_book) {
    const char *before = had_book ? old_value : file_value;
    CHECK(test, start_with(had_book));
    CHECK(test, simfs_fault(book_kit_disk(), &row->fault));
    CHECK_EQ_I64(test, secrets_book_kit_set(7, new_value), row->told);
    check_memory(test, row, before);
    check_disk_has(test, row->lands ? new_value : before, had_book || row->lands);
}

static void t_every_failed_write_leaves_the_old_book_or_the_new_one(ctest_t *test) {
    for (size_t index = 0; index < FAULT_COUNT; index++) {
        check_one_fault(test, &faults[index], false);
        check_one_fault(test, &faults[index], true);
    }
}

static void check_dying_change(ctest_t *test, secrets_key_kind kind, uint64_t step) {
    bool landed = step == 4;
    CHECK(test, start_with(true));
    CHECK_EQ_I64(test, secrets_book_kit_set(7, new_value), SECRETS_KEY_OK);
    CHECK(test, simfs_fault(book_kit_disk(), &(simfs_fault_t){SIMFS_FAULT_DIE, step}));
    CHECK_EQ_I64(test, secrets_book_kit_apply(kind, 7, ""), SECRETS_KEY_E_UNSURE);
    CHECK(test, kit_empty(kit_for_host("ALPHA_TOKEN", api)));
    CHECK(test, simfs_revive(book_kit_disk()));
    CHECK_EQ_I64(test, book_kit_reopen(), SECRETS_OK);
    CHECK(test, memory_is_the_disk());
    CHECK(test, alpha_is(new_value) != landed);
    CHECK_EQ_U64(test, kit_store()->keys.book.changes, landed ? 3 : 2);
}

static void t_every_kind_of_change_survives_a_crash_at_each_step(ctest_t *test) {
    for (uint64_t step = 1; step <= 4; step++) {
        check_dying_change(test, SECRETS_KEY_BACK, step);
        check_dying_change(test, SECRETS_KEY_REMOVE, step);
    }
}

static void t_a_change_works_after_a_failed_one(ctest_t *test) {
    CHECK(test, book_kit_fresh() && secrets_book_kit_set(7, old_value) == SECRETS_KEY_OK);
    CHECK(test, simfs_fault(book_kit_disk(), &(simfs_fault_t){SIMFS_FAULT_CRASH, 3}));
    CHECK_EQ_I64(test, secrets_book_kit_set(7, new_value), SECRETS_KEY_E_FILE);
    CHECK_EQ_I64(test, secrets_book_kit_set(2, "123456789"), SECRETS_KEY_OK);
    CHECK(test, alpha_is(old_value) && memory_is_the_disk());
}

static void t_a_change_is_one_replace_of_a_private_file(ctest_t *test) {
    uint16_t mode = 0;
    uint64_t steps;
    CHECK(test, book_kit_fresh() && book_kit_disk_empty());
    steps = simfs_steps(book_kit_disk());
    CHECK_EQ_I64(test, secrets_book_kit_set(7, old_value), SECRETS_KEY_OK);
    CHECK_EQ_U64(test, simfs_steps(book_kit_disk()) - steps, 4);
    CHECK(test, simfs_mode(book_kit_disk(), secrets_kit_view("keys.book"), &mode));
    CHECK_EQ_U64(test, mode, 0600);
    CHECK(test, memory_is_the_disk() && book_kit_scratch_zero());
    steps = simfs_steps(book_kit_disk());
    CHECK_EQ_I64(test, secrets_book_kit_set(7, old_value), SECRETS_KEY_E_SAME);
    CHECK_EQ_U64(test, simfs_steps(book_kit_disk()) - steps, 0);
}

static void t_a_missing_file_is_an_empty_book_with_a_fresh_salt(ctest_t *test) {
    static const uint8_t zero[KEYBOOK_SALT_BYTES];
    uint8_t first[KEYBOOK_SALT_BYTES];
    CHECK(test, book_kit_fresh() && book_kit_disk_empty());
    CHECK(test, core_buf_len(kit_why()) == 0 && book_kit_scratch_zero());
    memcpy(first, kit_store()->keys.book.salt, sizeof first);
    CHECK_EQ_I64(test, book_kit_reopen(), SECRETS_OK);
    CHECK(test, memcmp(first, zero, sizeof first) != 0);
    CHECK(test, memcmp(first, kit_store()->keys.book.salt, sizeof first) != 0);
    CHECK(test, alpha_is(file_value) && kit_store()->keys.book.count == 0);
}

static void check_damaged(ctest_t *test, size_t len) {
    keybook_fact facts;
    CHECK(test, book_kit_disk_put(disk_bytes, len));
    CHECK_EQ_I64(test, book_kit_reopen(), SECRETS_E_FILE);
    CHECK(test, kit_why_is("the key book is damaged or of another version; its keys are not used and none can be changed"));
    CHECK(test, alpha_is_silent() && !kit_store_holds(old_value) && book_kit_scratch_zero());
    CHECK_EQ_I64(test, secrets_key_facts(kit_store(), 7, &facts), SECRETS_KEY_E_FILE);
    CHECK_EQ_I64(test, secrets_book_kit_set(7, new_value), SECRETS_KEY_E_FILE);
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_REMOVE, 7, ""), SECRETS_KEY_E_FILE);
    CHECK(test, !kit_store_holds(new_value) && alpha_is_silent());
    if (len <= sizeof disk_later) {
        CHECK(test, book_kit_disk_take(disk_later));
        CHECK_EQ_MEM(test, disk_later, len, disk_bytes, len);
    }
}

static void t_a_damaged_file_is_never_used_and_never_overwritten(ctest_t *test) {
    static const size_t places[] = {0, 8, 24, 130, KEYBOOK_FILE_BYTES - 1};
    CHECK(test, book_kit_fresh() && secrets_book_kit_set(7, old_value) == SECRETS_KEY_OK && book_kit_disk_take(disk_bytes));
    check_damaged(test, 0);
    check_damaged(test, 1);
    check_damaged(test, KEYBOOK_FILE_BYTES - 1);
    check_damaged(test, KEYBOOK_FILE_BYTES + 1);
    for (size_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        disk_bytes[places[index]] ^= 1u;
        check_damaged(test, KEYBOOK_FILE_BYTES);
        disk_bytes[places[index]] ^= 1u;
    }
}

static void t_changes_work_again_once_the_damaged_file_is_gone(ctest_t *test) {
    CHECK(test, book_kit_disk_clear() && book_kit_disk_put("broken", 6));
    CHECK_EQ_I64(test, book_kit_reopen(), SECRETS_E_FILE);
    CHECK_EQ_I64(test, secrets_book_kit_set(7, new_value), SECRETS_KEY_E_FILE);
    CHECK_EQ_I64(test, simfs_remove(book_kit_disk(), secrets_kit_view("keys.book")), PORTS_KFS_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(7, new_value), SECRETS_KEY_OK);
    CHECK(test, alpha_is(new_value) && memory_is_the_disk());
}

static void t_a_repaired_file_is_read_before_the_next_change(ctest_t *test) {
    CHECK(test, book_kit_fresh() && secrets_book_kit_set(7, old_value) == SECRETS_KEY_OK && book_kit_disk_take(disk_bytes));
    CHECK(test, book_kit_disk_put("broken", 6) && book_kit_reopen() == SECRETS_E_FILE);
    CHECK_EQ_I64(test, secrets_kit_take("session", "pay.example.net", "fake-taken-pay"), SECRETS_OK);
    CHECK(test, book_kit_disk_put(disk_bytes, KEYBOOK_FILE_BYTES));
    CHECK_EQ_I64(test, secrets_book_kit_set(2, "123456789"), SECRETS_KEY_OK);
    CHECK(test, alpha_is(old_value) && memory_is_the_disk());
    CHECK(test, kit_empty(kit_taken("session", "pay.example.net")));
}

static void t_an_unreadable_file_closes_no_other_secret(ctest_t *test) {
    CHECK(test, start_with(true));
    CHECK(test, simfs_fault(book_kit_disk(), &(simfs_fault_t){SIMFS_FAULT_DIE, 1}));
    CHECK_EQ_I64(test, secrets_book_kit_set(7, new_value), SECRETS_KEY_E_UNSURE);
    CHECK_EQ_I64(test, book_kit_reopen(), SECRETS_E_FILE);
    CHECK(test, kit_why_is("cannot read the key book") && alpha_is_silent());
    CHECK(test, kit_is(kit_for_host("OTHER_KEY", api), "fake-file-other-0003"));
}

static void t_without_random_bytes_no_book_is_started(ctest_t *test) {
    secrets_keys_config config;
    CHECK(test, book_kit_fresh());
    config = book_kit_config();
    config.random = simrng_port(NULL);
    CHECK_EQ_I64(test, secrets_keys_open(kit_store(), &config, kit_why()), SECRETS_E_FILE);
    CHECK(test, kit_why_is("no random bytes for a new key book") && alpha_is_silent());
    CHECK_EQ_I64(test, secrets_book_kit_set(7, new_value), SECRETS_KEY_E_FILE);
    CHECK(test, book_kit_disk_empty() && kit_empty(kit_local("HOOK_SECRET")));
}

static void check_shut(ctest_t *test) {
    CHECK_EQ_I64(test, kit_store()->keys.state, SECRETS_BOOK_UNUSABLE);
    CHECK(test, alpha_is_silent() && kit_empty(kit_local("ALPHA_TOKEN")) && kit_empty(kit_local("HOOK_SECRET")));
    CHECK(test, kit_is(kit_for_host("OTHER_KEY", api), "fake-file-other-0003"));
    CHECK(test, kit_is(secrets_kit_walk(api, 0), "fake-file-other-0003") && kit_empty(secrets_kit_walk(api, 1)));
}

static void t_a_shut_table_gives_no_value_and_takes_no_change(ctest_t *test) {
    secrets_keys_config config = book_kit_config();
    keybook_fact facts;
    CHECK(test, book_kit_fresh() && secrets_book_kit_set(7, old_value) == SECRETS_KEY_OK);
    CHECK(test, secrets_keys_shut(kit_store(), config.rules, config.rule_count));
    CHECK(test, !kit_store_holds(old_value));
    check_shut(test);
    CHECK_EQ_I64(test, secrets_key_facts(kit_store(), 7, &facts), SECRETS_KEY_E_FILE);
    CHECK_EQ_I64(test, secrets_book_kit_set(7, new_value), SECRETS_KEY_E_FILE);
    CHECK(test, !secrets_keys_keep(kit_store()));
    check_shut(test);
    CHECK_EQ_I64(test, book_kit_reopen(), SECRETS_OK);
    CHECK(test, alpha_is(old_value));
}

static void t_a_table_that_cannot_be_shut_says_so(ctest_t *test) {
    secrets_keys_config config = book_kit_config();
    CHECK(test, book_kit_fresh());
    CHECK(test, !secrets_keys_shut(NULL, config.rules, config.rule_count));
    CHECK(test, !secrets_keys_shut(kit_store(), NULL, 0));
    CHECK_EQ_I64(test, kit_store()->keys.state, SECRETS_BOOK_CLOSED);
}

static void t_an_empty_book_is_kept_on_purpose_only(ctest_t *test) {
    uint16_t mode = 0;
    CHECK(test, book_kit_fresh() && book_kit_disk_empty());
    CHECK(test, secrets_keys_keep(kit_store()) && book_kit_scratch_zero());
    CHECK(test, simfs_mode(book_kit_disk(), secrets_kit_view("keys.book"), &mode) && mode == 0600);
    CHECK(test, memory_is_the_disk() && kit_store()->keys.book.count == 0);
}

static void t_a_book_that_cannot_be_kept_says_so(ctest_t *test) {
    CHECK(test, book_kit_fresh());
    CHECK(test, simfs_fault(book_kit_disk(), &(simfs_fault_t){SIMFS_FAULT_NO_SPACE, 1}));
    CHECK(test, !secrets_keys_keep(kit_store()) && book_kit_scratch_zero());
    CHECK(test, !secrets_keys_keep(NULL));
}

static void t_a_spent_book_that_cannot_remove_is_wiped_and_unusable(ctest_t *test) {
    CHECK(test, start_with(true));
    CHECK_EQ_I64(test, secrets_book_kit_set(2, "123456789"), SECRETS_KEY_OK);
    kit_store()->keys.book.changes = UINT64_MAX - 1u;
    CHECK(test, simfs_fault(book_kit_disk(), &(simfs_fault_t){SIMFS_FAULT_NO_SPACE, 1}));
    CHECK_EQ_I64(test, secrets_book_kit_set(7, new_value), SECRETS_KEY_E_UNSURE);
    CHECK_EQ_I64(test, kit_store()->keys.state, SECRETS_BOOK_UNUSABLE);
    CHECK(test, alpha_is_silent());
    CHECK(test, !kit_store_holds(old_value) && !kit_store_holds("123456789"));
}

CTEST_SUITE("secrets_book_disk",
            {"a_spent_book_that_cannot_remove_is_wiped_and_unusable",
             t_a_spent_book_that_cannot_remove_is_wiped_and_unusable},
            {"a_shut_table_gives_no_value_and_takes_no_change", t_a_shut_table_gives_no_value_and_takes_no_change},
            {"a_table_that_cannot_be_shut_says_so", t_a_table_that_cannot_be_shut_says_so},
            {"a_book_that_cannot_be_kept_says_so", t_a_book_that_cannot_be_kept_says_so},
            {"an_empty_book_is_kept_on_purpose_only", t_an_empty_book_is_kept_on_purpose_only},
            {"every_failed_write_leaves_the_old_book_or_the_new_one", t_every_failed_write_leaves_the_old_book_or_the_new_one},
            {"every_kind_of_change_survives_a_crash_at_each_step", t_every_kind_of_change_survives_a_crash_at_each_step},
            {"a_change_works_after_a_failed_one", t_a_change_works_after_a_failed_one},
            {"a_change_is_one_replace_of_a_private_file", t_a_change_is_one_replace_of_a_private_file},
            {"a_missing_file_is_an_empty_book_with_a_fresh_salt", t_a_missing_file_is_an_empty_book_with_a_fresh_salt},
            {"a_damaged_file_is_never_used_and_never_overwritten", t_a_damaged_file_is_never_used_and_never_overwritten},
            {"changes_work_again_once_the_damaged_file_is_gone", t_changes_work_again_once_the_damaged_file_is_gone},
            {"a_repaired_file_is_read_before_the_next_change", t_a_repaired_file_is_read_before_the_next_change},
            {"an_unreadable_file_closes_no_other_secret", t_an_unreadable_file_closes_no_other_secret},
            {"without_random_bytes_no_book_is_started", t_without_random_bytes_no_book_is_started})
