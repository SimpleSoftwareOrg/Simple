#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/root/src/root_production.h"
#include "lib/drv/rootkeys/rootkeys.h"
#include "lib/io/posix_rand/posix_rand.h"

enum { KEYDIR_PATH_BYTES = 4200, KEYDIR_WHY_BYTES = 256, KEYDIR_FILE_BYTES = 70000 };

static const char KEYDIR_FIRST[] = "zz-invented-first-value-0001";
static const char KEYDIR_THIRD[] = "zz-invented-third-value-00003";
static const char KEYDIR_SECOND[] = "zz-invented-second-value-0002";
static const keybook_rule KEYDIR_RULES[] = {{.number = 1, .host_count = 1, .form = KEYBOOK_FORM_LONG_KEY,
                                             .account = KEYBOOK_ACCOUNT_TEST, .name = "ALPHA_KEY",
                                             .hosts = {"api.alpha.example"}, .service = "Alpha", .title = "Alpha key",
                                             .hint = "from Alpha"}};

static char dir_path[KEYDIR_PATH_BYTES];
static char book_path[KEYDIR_PATH_BYTES];
static char left_path[KEYDIR_PATH_BYTES];
static root_keydir keydir;
static posix_fs_sys_t keydir_sys;
static secrets store;
static bool rename_dies;
static bool last_sync_fails;
static bool renamed;
static bool swaps;
static unsigned char older[KEYDIR_FILE_BYTES];
static size_t older_len;

static bool named(char *into, const char *suffix) {
    const char *base = getenv("TMPDIR");
    int wrote = snprintf(into, KEYDIR_PATH_BYTES, "%s/keydir-%ld%s", base == NULL || base[0] == '\0' ? "." : base, (long)getpid(), suffix);
    return wrote > 0 && wrote < KEYDIR_PATH_BYTES;
}

static int64_t keydir_rename(void *context, int directory, const char *from, const char *into) {
    if (rename_dies) return -EIO;
    renamed = true;
    return posix_fs_sys_libc.renameat(context, directory, from, into);
}

static int64_t keydir_unlink(void *context, int directory, const char *name) {
    if (rename_dies) return -EIO;
    return posix_fs_sys_libc.unlinkat(context, directory, name);
}

static bool older_kept(void) {
    FILE *file = fopen(book_path, "rb");
    if (file == NULL) return false;
    older_len = fread(older, 1, sizeof older, file);
    return fclose(file) == 0 && older_len > 0 && older_len < sizeof older;
}

static bool older_put_back(void) {
    FILE *file = fopen(book_path, "wb");
    bool written;
    if (file == NULL) return false;
    written = fwrite(older, 1, older_len, file) == older_len;
    return fclose(file) == 0 && written;
}

static int64_t keydir_fsync(void *context, int handle) {
    if (last_sync_fails && renamed) {
        if (swaps && !older_put_back()) abort();
        return -EIO;
    }
    return posix_fs_sys_libc.fsync(context, handle);
}

static bool prepared(void) {
    rename_dies = false;
    last_sync_fails = false;
    renamed = false;
    swaps = false;
    keydir_sys = posix_fs_sys_libc;
    keydir_sys.renameat = keydir_rename;
    keydir_sys.unlinkat = keydir_unlink;
    keydir_sys.fsync = keydir_fsync;
    return named(dir_path, "") && named(book_path, "/keys.book") && named(left_path, "/.keys.book.tmp") && mkdir(dir_path, 0700) == 0;
}

static bool cleared(void) {
    posix_fs_close(&keydir.files);
    (void)unlink(book_path);
    (void)unlink(left_path);
    return rmdir(dir_path) == 0;
}

static bool opened(void) {
    static char why_bytes[KEYDIR_WHY_BYTES];
    secrets_keys_config config = {.file = root_keys_book_file, .random = prand_port(), .rules = KEYDIR_RULES, .rule_count = 1};
    core_buf_t why;
    memset(&store, 0, sizeof store);
    if (!root_keydir_open(&keydir, &keydir_sys, dir_path)) return false;
    config.dir = posix_fs_port(&keydir.files);
    return core_buf_init(&why, why_bytes, sizeof why_bytes) && secrets_keys_open(&store, &config, &why) == SECRETS_OK;
}

static secrets_key_rc changed(const char *value) {
    secrets_change change = {.kind = SECRETS_KEY_SET, .number = 1, .value = core_str_from_cstr(value), .person = 7, .seconds = 1800000000};
    keybook_fact facts;
    return secrets_key_change(&store, &change, &facts);
}

static bool in_use(const char *value) {
    core_str_t found = secrets_for_host(&store, core_str_from_cstr("ALPHA_KEY"), core_str_from_cstr("api.alpha.example"));
    return core_str_eq(found, core_str_from_cstr(value));
}

static bool file_holds(const char *path, const char *value) {
    static char bytes[KEYDIR_FILE_BYTES];
    FILE *file = fopen(path, "rb");
    size_t len;
    if (file == NULL) return false;
    len = fread(bytes, 1, sizeof bytes, file);
    (void)fclose(file);
    return core_str_find((core_str_t){bytes, len}, core_str_from_cstr(value)) != CORE_NPOS;
}

static void t_a_key_is_kept_in_a_private_file_and_read_again(ctest_t *test) {
    struct stat found;
    CHECK(test, prepared() && opened());
    CHECK_EQ_I64(test, changed(KEYDIR_FIRST), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, stat(book_path, &found), 0);
    CHECK_EQ_U64(test, found.st_mode & 0777u, 0600u);
    CHECK_EQ_I64(test, changed(KEYDIR_SECOND), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, stat(book_path, &found), 0);
    CHECK_EQ_U64(test, found.st_mode & 0777u, 0600u);
    CHECK(test, access(left_path, F_OK) != 0);
    CHECK(test, opened() && in_use(KEYDIR_SECOND));
    CHECK(test, cleared());
}

static void t_a_file_that_a_crash_left_is_removed_at_the_start(ctest_t *test) {
    struct stat found;
    CHECK(test, prepared() && opened());
    CHECK_EQ_I64(test, changed(KEYDIR_FIRST), SECRETS_KEY_OK);
    rename_dies = true;
    CHECK_EQ_I64(test, changed(KEYDIR_SECOND), SECRETS_KEY_E_FILE);
    CHECK(test, file_holds(left_path, KEYDIR_SECOND));
    CHECK_EQ_I64(test, stat(left_path, &found), 0);
    CHECK_EQ_U64(test, found.st_mode & 0777u, 0600u);
    rename_dies = false;
    CHECK(test, opened() && in_use(KEYDIR_FIRST));
    CHECK(test, access(left_path, F_OK) != 0);
    CHECK(test, cleared());
}

static void t_a_left_file_that_cannot_be_removed_closes_the_directory(ctest_t *test) {
    CHECK(test, prepared());
    rename_dies = true;
    CHECK(test, !root_keydir_open(&keydir, &keydir_sys, dir_path));
    CHECK(test, !keydir.files.is_open);
    CHECK(test, cleared());
}

static void t_a_directory_open_to_others_is_refused(ctest_t *test) {
    static const uint32_t open_modes[] = {0701, 0702, 0704, 0710, 0720, 0740, 0755, 0777};
    CHECK(test, prepared());
    for (size_t index = 0; index < sizeof open_modes / sizeof open_modes[0]; index++) {
        CHECK_EQ_I64(test, chmod(dir_path, open_modes[index]), 0);
        CHECK(test, !root_keydir_open(&keydir, &keydir_sys, dir_path));
        CHECK(test, !keydir.files.is_open);
    }
    CHECK_EQ_I64(test, chmod(dir_path, 0700), 0);
    CHECK(test, root_keydir_open(&keydir, &keydir_sys, dir_path));
    CHECK(test, cleared());
}

static void t_a_link_to_the_directory_is_refused(ctest_t *test) {
    static char link_path[KEYDIR_PATH_BYTES];
    static root_keydir linked;
    CHECK(test, prepared() && opened());
    CHECK(test, snprintf(link_path, sizeof link_path, "/proc/self/fd/%d", (int)keydir.files.dir_fd) > 0);
    CHECK(test, access(link_path, R_OK | W_OK | X_OK) == 0);
    CHECK(test, !root_keydir_open(&linked, &keydir_sys, link_path));
    CHECK(test, !linked.files.is_open);
    CHECK(test, cleared());
}

static void t_only_a_private_directory_of_the_user_is_good(ctest_t *test) {
    struct stat found;
    CHECK(test, prepared() && opened());
    CHECK_EQ_I64(test, stat(dir_path, &found), 0);
    found.st_uid = 41;
    CHECK(test, root_keydir_private(&found, 41));
    CHECK(test, !root_keydir_private(&found, 42));
    CHECK(test, !root_keydir_private(&found, 0));
    CHECK_EQ_I64(test, changed(KEYDIR_FIRST), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, stat(book_path, &found), 0);
    CHECK(test, !root_keydir_private(&found, found.st_uid));
    CHECK(test, cleared());
}

static void t_a_missing_directory_is_not_made(ctest_t *test) {
    CHECK(test, prepared() && cleared());
    CHECK(test, !root_keydir_open(&keydir, &keydir_sys, dir_path));
    CHECK(test, access(dir_path, F_OK) != 0);
}

static void t_a_failed_last_sync_leaves_the_new_key_in_use(ctest_t *test) {
    CHECK(test, prepared() && opened());
    CHECK_EQ_I64(test, changed(KEYDIR_FIRST), SECRETS_KEY_OK);
    renamed = false;
    last_sync_fails = true;
    CHECK_EQ_I64(test, changed(KEYDIR_SECOND), SECRETS_KEY_OK);
    CHECK(test, renamed && in_use(KEYDIR_SECOND));
    last_sync_fails = false;
    CHECK(test, opened() && in_use(KEYDIR_SECOND));
    CHECK(test, cleared());
}

static void t_a_third_book_after_a_failed_write_is_not_believed(ctest_t *test) {
    CHECK(test, prepared() && opened());
    CHECK_EQ_I64(test, changed(KEYDIR_FIRST), SECRETS_KEY_OK);
    CHECK(test, older_kept());
    CHECK_EQ_I64(test, changed(KEYDIR_SECOND), SECRETS_KEY_OK);
    renamed = false;
    last_sync_fails = true;
    swaps = true;
    CHECK_EQ_I64(test, changed(KEYDIR_THIRD), SECRETS_KEY_E_UNSURE);
    CHECK(test, in_use("") && !in_use(KEYDIR_FIRST) && !in_use(KEYDIR_SECOND) && !in_use(KEYDIR_THIRD));
    CHECK(test, file_holds(book_path, KEYDIR_FIRST));
    CHECK(test, cleared());
}

static root_keydir second;

static void t_a_second_server_on_the_directory_is_refused(ctest_t *test) {
    CHECK(test, prepared() && opened());
    CHECK_EQ_I64(test, changed(KEYDIR_FIRST), SECRETS_KEY_OK);
    rename_dies = true;
    CHECK_EQ_I64(test, changed(KEYDIR_SECOND), SECRETS_KEY_E_FILE);
    rename_dies = false;
    CHECK(test, !root_keydir_open(&second, &keydir_sys, dir_path) && !second.files.is_open);
    CHECK(test, access(left_path, F_OK) == 0);
    CHECK_EQ_I64(test, changed(KEYDIR_SECOND), SECRETS_KEY_OK);
    CHECK(test, cleared());
}

static void t_the_real_world_gives_the_directory_back(ctest_t *test) {
    const root_world *world = root_world_real();
    ports_kfs_t files;
    CHECK(test, prepared() && world != NULL);
    CHECK(test, world->open(world->context, ROOT_PLACE_KEYS, dir_path, &files));
    CHECK(test, !root_keydir_open(&second, &keydir_sys, dir_path));
    world->close(world->context, ROOT_PLACE_KEYS);
    CHECK(test, root_keydir_open(&second, &keydir_sys, dir_path));
    posix_fs_close(&second.files);
    CHECK(test, opened() && cleared());
}

static void t_a_stop_between_two_looks_at_the_world_is_kept(ctest_t *test) {
    const root_world *world = root_world_real();
    CHECK(test, world != NULL && !world->stopping(world->context));
    CHECK_EQ_I64(test, raise(SIGTERM), 0);
    world = root_world_real();
    CHECK(test, world != NULL && world->stopping(world->context));
}

static void t_the_next_server_gets_the_directory_when_the_first_closes(ctest_t *test) {
    CHECK(test, prepared() && opened());
    CHECK_EQ_I64(test, changed(KEYDIR_SECOND), SECRETS_KEY_OK);
    posix_fs_close(&keydir.files);
    CHECK(test, root_keydir_open(&second, &keydir_sys, dir_path));
    CHECK(test, !root_keydir_open(&keydir, &keydir_sys, dir_path));
    posix_fs_close(&second.files);
    CHECK(test, opened() && in_use(KEYDIR_SECOND));
    CHECK(test, cleared());
}

static void t_a_book_that_others_can_use_is_refused(ctest_t *test) {
    static const uint32_t open_modes[] = {0604, 0602, 0640, 0620, 0666};
    CHECK(test, prepared() && opened());
    CHECK_EQ_I64(test, changed(KEYDIR_FIRST), SECRETS_KEY_OK);
    for (size_t index = 0; index < sizeof open_modes / sizeof open_modes[0]; index++) {
        CHECK_EQ_I64(test, chmod(book_path, open_modes[index]), 0);
        CHECK(test, !root_keydir_open(&keydir, &keydir_sys, dir_path));
    }
    CHECK_EQ_I64(test, chmod(book_path, 0600), 0);
    CHECK(test, opened() && in_use(KEYDIR_FIRST));
    CHECK(test, cleared());
}

static void t_a_refused_book_takes_the_file_for_a_new_one_with_it(ctest_t *test) {
    static char new_path[KEYDIR_PATH_BYTES];
    FILE *file;
    CHECK(test, prepared() && named(new_path, "/keys.new") && opened());
    CHECK_EQ_I64(test, changed(KEYDIR_FIRST), SECRETS_KEY_OK);
    CHECK_EQ_I64(test, chmod(book_path, 0640), 0);
    file = fopen(new_path, "wb");
    CHECK(test, file != NULL && fclose(file) == 0);
    CHECK(test, !root_keydir_open(&keydir, &keydir_sys, dir_path));
    CHECK(test, access(new_path, F_OK) != 0 && access(book_path, F_OK) == 0);
    CHECK(test, cleared());
}

static void t_a_book_that_is_no_plain_file_is_refused(ctest_t *test) {
    CHECK(test, prepared());
    CHECK_EQ_I64(test, mkdir(book_path, 0700), 0);
    CHECK(test, !root_keydir_open(&keydir, &keydir_sys, dir_path) && !keydir.files.is_open);
    CHECK_EQ_I64(test, rmdir(book_path), 0);
    CHECK(test, cleared());
}

static void t_only_a_private_file_of_the_user_is_a_good_book(ctest_t *test) {
    posix_fs_lstat_info found = {.owner_uid = 41, .mode = 0600};
    CHECK(test, root_keybook_private(POSIX_FS_LSTAT_REGULAR, &found, 41));
    CHECK(test, !root_keybook_private(POSIX_FS_LSTAT_REGULAR, &found, 0));
    CHECK(test, !root_keybook_private(POSIX_FS_LSTAT_SYMLINK, &found, 41));
    CHECK(test, !root_keybook_private(POSIX_FS_LSTAT_NOT_REGULAR, &found, 41));
    CHECK(test, !root_keybook_private(POSIX_FS_LSTAT_PERM, &found, 41));
    CHECK(test, !root_keybook_private(POSIX_FS_LSTAT_IO, &found, 41));
    found.mode = 0601;
    CHECK(test, !root_keybook_private(POSIX_FS_LSTAT_REGULAR, &found, 41));
    CHECK(test, root_keybook_private(POSIX_FS_LSTAT_MISSING, &found, 0));
}

CTEST_SUITE("root_keydir",
            {"only_a_private_file_of_the_user_is_a_good_book", t_only_a_private_file_of_the_user_is_a_good_book},
            {"a_second_server_on_the_directory_is_refused", t_a_second_server_on_the_directory_is_refused},
            {"a_stop_between_two_looks_at_the_world_is_kept", t_a_stop_between_two_looks_at_the_world_is_kept},
            {"the_real_world_gives_the_directory_back", t_the_real_world_gives_the_directory_back},
            {"the_next_server_gets_the_directory_when_the_first_closes", t_the_next_server_gets_the_directory_when_the_first_closes},
            {"a_book_that_others_can_use_is_refused", t_a_book_that_others_can_use_is_refused},
            {"a_refused_book_takes_the_file_for_a_new_one_with_it", t_a_refused_book_takes_the_file_for_a_new_one_with_it},
            {"a_book_that_is_no_plain_file_is_refused", t_a_book_that_is_no_plain_file_is_refused},
            {"a_third_book_after_a_failed_write_is_not_believed", t_a_third_book_after_a_failed_write_is_not_believed},
            {"a_key_is_kept_in_a_private_file_and_read_again", t_a_key_is_kept_in_a_private_file_and_read_again},
            {"a_file_that_a_crash_left_is_removed_at_the_start", t_a_file_that_a_crash_left_is_removed_at_the_start},
            {"a_left_file_that_cannot_be_removed_closes_the_directory", t_a_left_file_that_cannot_be_removed_closes_the_directory},
            {"a_directory_open_to_others_is_refused", t_a_directory_open_to_others_is_refused},
            {"a_link_to_the_directory_is_refused", t_a_link_to_the_directory_is_refused},
            {"only_a_private_directory_of_the_user_is_good", t_only_a_private_directory_of_the_user_is_good},
            {"a_missing_directory_is_not_made", t_a_missing_directory_is_not_made},
            {"a_failed_last_sync_leaves_the_new_key_in_use", t_a_failed_last_sync_leaves_the_new_key_in_use})
