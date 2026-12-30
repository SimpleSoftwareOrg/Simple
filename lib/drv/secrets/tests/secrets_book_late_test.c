#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/secrets/tests/secrets_book_kit.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { LATE_PATH = 1024, LATE_NAME = LATE_PATH + 16 };

typedef enum late_end { LATE_NEW = 0, LATE_OLD = 1, LATE_GONE = 2, LATE_FOREIGN = 3, LATE_UNREADABLE = 4 } late_end;

static const char api[] = "api.example.com";
static const char old_value[] = "fake-book-alpha-first";
static const char new_value[] = "fake-book-alpha-second";
static const char late_file[] = "keys.book";

static char late_path[LATE_PATH];
static char late_name[LATE_NAME];
static posix_fs_t late_files;
static posix_fs_sys_t late_sys;
static late_end late_ending;
static bool late_fails;

static void late_spoil(void) {
    FILE *file;
    if (late_ending == LATE_GONE) {
        (void)unlink(late_name);
    }
    if (late_ending != LATE_FOREIGN) {
        return;
    }
    file = fopen(late_name, "wb");
    if (file != NULL) {
        (void)fputs(old_value, file);
        (void)fclose(file);
    }
}

static int64_t late_fsync(void *context, int handle) {
    if (!late_fails || handle != late_files.dir_fd) {
        return posix_fs_sys_libc.fsync(context, handle);
    }
    late_spoil();
    return -EIO;
}

static int64_t late_rename(void *context, int directory, const char *from, const char *into) {
    if (late_fails && late_ending == LATE_OLD) {
        return -EIO;
    }
    return posix_fs_sys_libc.renameat(context, directory, from, into);
}

static int64_t late_read(void *context, int handle, void *bytes, size_t len) {
    if (late_fails && late_ending == LATE_UNREADABLE) {
        return -EIO;
    }
    return posix_fs_sys_libc.read(context, handle, bytes, len);
}

static bool late_paths(void) {
    const char *base = getenv("TMPDIR");
    const char *under = base == NULL || base[0] == 0 ? "." : base;
    int path = snprintf(late_path, sizeof late_path, "%s/keybook-%ld", under, (long)getpid());
    int name = snprintf(late_name, sizeof late_name, "%s/%s", late_path, late_file);
    return path > 0 && (size_t)path < sizeof late_path && name > 0 && (size_t)name < sizeof late_name;
}

static bool open_book(void) {
    secrets_keys_config config = book_kit_config();
    config.dir = posix_fs_port(&late_files);
    config.file = core_str_from_cstr(late_file);
    return kit_load(book_kit_credentials) == SECRETS_OK && kit_reset_why(KIT_WHY_BYTES) &&
           secrets_keys_open(kit_store(), &config, kit_why()) == SECRETS_OK;
}

static bool start_real(late_end ending) {
    late_fails = false;
    late_ending = ending;
    late_sys = posix_fs_sys_libc;
    late_sys.fsync = late_fsync;
    late_sys.renameat = late_rename;
    late_sys.read = late_read;
    return late_paths() && posix_fs_open(&late_files, &late_sys, NULL, (posix_fs_dir_t){late_path, 0700}) == PORTS_KFS_OK && open_book();
}

static bool end_real(void) {
    posix_fs_close(&late_files);
    (void)unlink(late_name);
    return rmdir(late_path) == 0;
}

static core_str_t alpha(void) { return kit_for_host("ALPHA_TOKEN", api); }

static void check_alpha_is_gone(ctest_t *test) {
    CHECK(test, kit_empty(alpha()));
    CHECK(test, !kit_store_holds(old_value) && !kit_store_holds(new_value));
}

static void check_done(ctest_t *test, secrets_key_kind kind, const char *value, uint64_t change) {
    CHECK_EQ_I64(test, secrets_book_kit_apply(kind, 7, value), SECRETS_KEY_OK);
    CHECK_EQ_U64(test, book_kit_facts()->change, change);
    CHECK_EQ_U64(test, kit_store()->keys.book.changes, change);
    CHECK(test, book_kit_scratch_zero());
}

static void t_a_change_whose_last_sync_fails_is_in_force_at_once(ctest_t *test) {
    CHECK(test, start_real(LATE_NEW));
    check_done(test, SECRETS_KEY_SET, old_value, 1);
    CHECK_EQ_I64(test, secrets_kit_take("access_token", api, "fake-taken-api"), SECRETS_OK);
    late_fails = true;
    check_done(test, SECRETS_KEY_SET, new_value, 2);
    CHECK(test, kit_is(alpha(), new_value) && kit_empty(kit_taken("access_token", api)));
    check_done(test, SECRETS_KEY_BACK, "", 3);
    CHECK(test, kit_is(alpha(), old_value));
    check_done(test, SECRETS_KEY_REMOVE, "", 4);
    check_alpha_is_gone(test);
    late_fails = false;
    CHECK(test, open_book() && kit_empty(alpha()));
    CHECK_EQ_U64(test, kit_store()->keys.book.changes, 4);
    CHECK(test, end_real());
}

static void check_later_changes(ctest_t *test) {
    late_fails = false;
    CHECK_EQ_I64(test, secrets_book_kit_set(7, new_value), SECRETS_KEY_E_FILE);
    CHECK_EQ_I64(test, secrets_book_kit_set(2, "987654321"), SECRETS_KEY_E_FILE);
    CHECK(test, kit_empty(alpha()));
}

static void check_unsure(ctest_t *test, late_end ending, secrets_key_kind kind) {
    CHECK(test, start_real(ending));
    CHECK_EQ_I64(test, secrets_book_kit_set(7, old_value), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, secrets_book_kit_set(2, "123456789"), SECRETS_KEY_OK);
    late_fails = true;
    CHECK_EQ_I64(test, secrets_book_kit_apply(kind, 7, kind == SECRETS_KEY_SET ? new_value : ""), SECRETS_KEY_E_UNSURE);
    check_alpha_is_gone(test);
    CHECK(test, kit_is(kit_for_host("BETA_ID", api), "123456789"));
    check_later_changes(test);
    CHECK(test, end_real());
}

static void t_an_unknown_outcome_takes_the_key_out_of_use(ctest_t *test) {
    static const late_end endings[] = {LATE_GONE, LATE_FOREIGN, LATE_UNREADABLE};
    for (size_t index = 0; index < sizeof endings / sizeof endings[0]; index++) {
        check_unsure(test, endings[index], SECRETS_KEY_REMOVE);
        check_unsure(test, endings[index], SECRETS_KEY_SET);
    }
}

static void t_an_unknown_first_key_does_not_fall_back_to_the_credentials_file(ctest_t *test) {
    CHECK(test, start_real(LATE_UNREADABLE));
    CHECK(test, kit_is(alpha(), "fake-file-alpha-0001"));
    late_fails = true;
    CHECK_EQ_I64(test, secrets_book_kit_set(7, new_value), SECRETS_KEY_E_UNSURE);
    check_later_changes(test);
    CHECK(test, end_real());
}

static void t_a_failure_that_left_the_old_book_changes_nothing(ctest_t *test) {
    CHECK(test, start_real(LATE_OLD));
    late_fails = true;
    CHECK_EQ_I64(test, secrets_book_kit_set(7, new_value), SECRETS_KEY_E_FILE);
    CHECK(test, kit_is(alpha(), "fake-file-alpha-0001"));
    late_fails = false;
    CHECK_EQ_I64(test, secrets_book_kit_set(7, old_value), SECRETS_KEY_OK);
    late_fails = true;
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_REMOVE, 7, ""), SECRETS_KEY_E_FILE);
    CHECK(test, kit_is(alpha(), old_value));
    late_fails = false;
    CHECK_EQ_I64(test, secrets_book_kit_apply(SECRETS_KEY_REMOVE, 7, ""), SECRETS_KEY_OK);
    CHECK(test, end_real());
}

static bool never_passes(void *context, const keybook_fact *facts) {
    uint64_t *change = context;
    *change = facts->change;
    return false;
}

static void t_a_gate_sees_the_new_facts_and_can_stop_the_change(ctest_t *test) {
    uint64_t change = 0;
    keybook_fact facts;
    secrets_gate gate = {.context = &change, .passes = never_passes};
    secrets_change asked = {SECRETS_KEY_SET, 7, core_str_from_cstr(new_value), 6, 1700000000};
    uint64_t steps;
    CHECK(test, book_kit_fresh() && secrets_book_kit_set(7, old_value) == SECRETS_KEY_OK);
    steps = simfs_steps(book_kit_disk());
    CHECK_EQ_I64(test, secrets_key_change_if(kit_store(), &asked, &gate, &facts), SECRETS_KEY_E_GATE);
    CHECK(test, change == 2 && facts.change == 0 && kit_is(alpha(), old_value));
    CHECK_EQ_U64(test, simfs_steps(book_kit_disk()), steps);
    CHECK(test, book_kit_scratch_zero() && !kit_store_holds(new_value));
    gate.passes = NULL;
    CHECK_EQ_I64(test, secrets_key_change_if(kit_store(), &asked, &gate, &facts), SECRETS_KEY_E_ARG);
}

CTEST_SUITE("secrets_book_late",
            {"a_change_whose_last_sync_fails_is_in_force_at_once", t_a_change_whose_last_sync_fails_is_in_force_at_once},
            {"an_unknown_outcome_takes_the_key_out_of_use", t_an_unknown_outcome_takes_the_key_out_of_use},
            {"an_unknown_first_key_does_not_fall_back_to_the_credentials_file",
             t_an_unknown_first_key_does_not_fall_back_to_the_credentials_file},
            {"a_failure_that_left_the_old_book_changes_nothing", t_a_failure_that_left_the_old_book_changes_nothing},
            {"a_gate_sees_the_new_facts_and_can_stop_the_change", t_a_gate_sees_the_new_facts_and_can_stop_the_change})
