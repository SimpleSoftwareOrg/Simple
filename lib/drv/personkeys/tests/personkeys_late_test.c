#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/personkeys/tests/personkeys_kit.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { LATE_PATH = 1024, LATE_NAME = LATE_PATH + 16, LATE_MODE = 0600, LATE_DIR_MODE = 0700, LATE_BITS = 0777 };

static const char ada_name[] = "Ada Example";
static const char late_book[] = "people.keys";
static const char late_list[] = "people.gone";

typedef struct late_copy {
    size_t length;
    uint8_t bytes[PERSONKEYS_KIT_IMAGE_BYTES];
} late_copy;

static char late_path[LATE_PATH];
static char late_name[LATE_NAME];
static posix_fs_t late_files;
static posix_fs_sys_t late_sys;
static uint64_t late_syncs;
static uint64_t late_fails_at;
static late_copy durable_book;
static late_copy durable_list;
static personkeys_kit_text text;

static int64_t late_fsync(void *context, int handle) {
    if (handle != late_files.dir_fd) return posix_fs_sys_libc.fsync(context, handle);
    late_syncs++;
    return late_syncs == late_fails_at ? -EIO : posix_fs_sys_libc.fsync(context, handle);
}

static bool name_of(const char *file) {
    int length = snprintf(late_name, sizeof late_name, "%s/%s", late_path, file);
    return length > 0 && (size_t)length < sizeof late_name;
}

static bool copy_of(const char *file, late_copy *copy) {
    FILE *stream = name_of(file) ? fopen(late_name, "rb") : NULL;
    if (stream == NULL) return false;
    copy->length = fread(copy->bytes, 1, sizeof copy->bytes, stream);
    return fclose(stream) == 0 && copy->length > 0u;
}

static bool put_back(const char *file, const late_copy *copy) {
    FILE *stream = name_of(file) ? fopen(late_name, "wb") : NULL;
    if (stream == NULL) return false;
    size_t written = fwrite(copy->bytes, 1, copy->length, stream);
    return fclose(stream) == 0 && written == copy->length;
}

static bool mode_is_0600(const char *file) {
    struct stat facts;
    return name_of(file) && stat(late_name, &facts) == 0 && (facts.st_mode & LATE_BITS) == LATE_MODE;
}

static personkeys_rc late_start(bool may_begin) {
    personkeys_config config = personkeys_kit_config();
    config.dir = posix_fs_port(&late_files);
    config.list_dir = posix_fs_port(&late_files);
    config.may_begin = may_begin;
    return personkeys_start(personkeys_kit_store(), &config);
}

static bool real_folder(void) {
    const char *base = getenv("TMPDIR");
    const char *under = base == NULL || base[0] == '\0' ? "." : base;
    int length = snprintf(late_path, sizeof late_path, "%s/personkeys-%ld", under, (long)getpid());
    late_sys = posix_fs_sys_libc;
    late_sys.fsync = late_fsync;
    late_syncs = 0;
    late_fails_at = 0;
    if (length <= 0 || (size_t)length >= sizeof late_path || !personkeys_kit_empty_disk()) return false;
    return posix_fs_open(&late_files, &late_sys, NULL, (posix_fs_dir_t){late_path, LATE_DIR_MODE}) == PORTS_KFS_OK;
}

static bool folder_gone(void) {
    posix_fs_close(&late_files);
    bool gone = name_of(late_book) && unlink(late_name) == 0;
    gone = name_of(late_list) && unlink(late_name) == 0 && gone;
    return rmdir(late_path) == 0 && gone;
}

static void ada_in_a_real_folder(ctest_t *test) {
    CHECK(test, real_folder());
    CHECK_EQ_I64(test, late_start(true), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_NAME, ada_name, &text), PERSONKEYS_OK);
    CHECK(test, copy_of(late_book, &durable_book) && copy_of(late_list, &durable_list));
}

static void t_mode(ctest_t *test) {
    ada_in_a_real_folder(test);
    CHECK(test, mode_is_0600(late_book) && mode_is_0600(late_list));
    CHECK_EQ_I64(test, personkeys_destroy(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK(test, mode_is_0600(late_book) && mode_is_0600(late_list));
    CHECK_EQ_I64(test, late_start(false), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_open(&text), PERSONKEYS_ERASED);
    CHECK(test, folder_gone());
}

static void destroyed_in_doubt(ctest_t *test, uint64_t sync) {
    ada_in_a_real_folder(test);
    late_fails_at = late_syncs + sync;
    CHECK_EQ_I64(test, personkeys_destroy(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_E_FILE);
}

static void t_destroyed_stays(ctest_t *test) {
    for (uint64_t sync = 1; sync <= 2u; sync++) {
        destroyed_in_doubt(test, sync);
        uint64_t before = late_syncs;
        CHECK_EQ_I64(test, personkeys_destroy(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
        CHECK_EQ_U64(test, late_syncs - before, 2);
        CHECK_EQ_I64(test, late_start(false), PERSONKEYS_OK);
        CHECK_EQ_I64(test, personkeys_kit_open(&text), PERSONKEYS_ERASED);
        CHECK(test, folder_gone());
    }
}

static void t_store_not_synced(ctest_t *test) {
    destroyed_in_doubt(test, 2);
    CHECK(test, put_back(late_book, &durable_book));
    CHECK_EQ_I64(test, late_start(false), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_open(&text), PERSONKEYS_ERASED);
    CHECK(test, folder_gone());
}

static void t_seen_is_not_synced(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    ada_in_a_real_folder(test);
    late_fails_at = late_syncs + 1u;
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(8), PERSONKEYS_KIT_NOW), PERSONKEYS_E_FILE);
    CHECK_EQ_I64(test, late_start(false), PERSONKEYS_OK);
    uint64_t before = late_syncs;
    late_fails_at = before + 1u;
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(8), PERSONKEYS_KIT_NOW), PERSONKEYS_E_FILE);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(8), PERSONKEYS_KIT_NOW), PERSONKEYS_HELD);
    CHECK_EQ_U64(test, late_syncs - before, 3);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(8), PERSONSEAL_NAME, ada_name, &text), PERSONKEYS_OK);
    CHECK_EQ_U64(test, late_syncs - before, 3);
    CHECK_EQ_I64(test, late_start(false), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_reads(&text, ada_name) && folder_gone());
}

static void t_first_seal_syncs(ctest_t *test) {
    personkeys_marks marks;
    ada_in_a_real_folder(test);
    CHECK_EQ_I64(test, late_start(false), PERSONKEYS_OK);
    late_fails_at = late_syncs + 2u;
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_NAME, ada_name, &text), PERSONKEYS_E_FILE);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_NAME, ada_name, &text), PERSONKEYS_OK);
    CHECK_EQ_I64(test, late_start(false), PERSONKEYS_OK);
    late_fails_at = late_syncs + 2u;
    CHECK_EQ_I64(test, personkeys_digests(personkeys_kit_store(), core_str_from_cstr("ada@club.example"), &marks), PERSONKEYS_E_FILE);
    CHECK_EQ_U64(test, marks.count, 0);
    CHECK_EQ_I64(test, personkeys_digests(personkeys_kit_store(), core_str_from_cstr("ada@club.example"), &marks), PERSONKEYS_OK);
    CHECK(test, marks.count == 1u && folder_gone());
}

CTEST_SUITE("personkeys_late", {"both_files_are_for_the_owner_only", t_mode},
            {"a_key_reported_destroyed_is_synced_first", t_destroyed_stays},
            {"the_list_alone_is_enough_to_destroy", t_store_not_synced},
            {"a_key_that_was_only_seen_is_synced_before_it_counts", t_seen_is_not_synced},
            {"the_first_seal_and_digest_after_a_start_sync_the_store", t_first_seal_syncs})
