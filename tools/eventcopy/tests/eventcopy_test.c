#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "ctest/ctest.h"
#include "tools/eventcopy/tests/ec_test_kit.h"

static char copied_buf[EC_LINE_ROOM];
static char large_buf[1450000];
static char aux_path[EC_PATH_ROOM];
static char script_buf[2048];
static char blob_hex[EC_HEX_BYTES];

static void test_first_copy_proves_itself(ctest_t *test) {
    size_t len = 0;
    CHECK(test, eck_setup("first"));
    CHECK(test, eck_add_blob("text", 4u, blob_hex));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    CHECK(test, eck_read_copied(copied_buf, sizeof copied_buf, &len) && strcmp(copied_buf, "one\ntwo\n") == 0);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf));
    CHECK(test, strstr(eck_buf, "events=8 new=8 blobs=1 new_blobs=1 held=0 odd=0 aside=0 proof=same records=2 ") != NULL);
}

static void test_second_copy_only_new(ctest_t *test) {
    size_t len = 0;
    CHECK(test, eck_setup("second"));
    CHECK(test, eck_add_blob("text", 4u, blob_hex));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    eck_put_events("one\ntwo\nthree\n", 14u);
    CHECK(test, eck_add_blob("more", 4u, blob_hex));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    CHECK(test, eck_read_copied(copied_buf, sizeof copied_buf, &len) && len == 14u);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf));
    CHECK(test, strstr(eck_buf, "new=6 blobs=2 new_blobs=1 ") != NULL);
}

static void test_nothing_new_is_good(ctest_t *test) {
    CHECK(test, eck_setup("same"));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf));
    CHECK(test, strstr(eck_buf, " new=0 ") != NULL && strstr(eck_buf, "proof=same") != NULL);
}

static void test_unfinished_end_replaced(ctest_t *test) {
    size_t len = 0;
    CHECK(test, eck_setup("torn"));
    eck_put_events("one\ntwo\nthr", 11u);
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    eck_put_events("one\ntwo\nfour\n", 13u);
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    CHECK(test, eck_read_copied(copied_buf, sizeof copied_buf, &len) && strcmp(copied_buf, "one\ntwo\nfour\n") == 0);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "aside=0") != NULL);
}

static bool read_single_aside(char *out, size_t cap) {
    static char path[EC_PATH_ROOM];
    size_t len = 0;
    DIR *handle = opendir(eck_home);
    if (handle == NULL) return false;
    struct dirent *entry;
    bool found = false;
    while ((entry = readdir(handle)) != NULL) {
        if (strncmp(entry->d_name, "events.raw.aside-", 17u) == 0) {
            found = tk_join_path(eck_home, entry->d_name, path, sizeof path) && tk_read_text(path, out, cap, &len);
            break;
        }
    }
    (void)closedir(handle);
    return found;
}

static void test_another_history_kept_aside(ctest_t *test) {
    size_t len = 0;
    CHECK(test, eck_setup("aside"));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    eck_put_events("new\n", 4u);
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    CHECK(test, eck_read_copied(copied_buf, sizeof copied_buf, &len) && strcmp(copied_buf, "new\n") == 0);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "aside=1") != NULL);
    CHECK_EQ_U64(test, eck_count_prefix(eck_home, "events.raw.aside-"), 1u);
    CHECK(test, read_single_aside(copied_buf, sizeof copied_buf) && strcmp(copied_buf, "one\ntwo\n") == 0);
}

static void test_changed_past_byte_aside(ctest_t *test) {
    CHECK(test, eck_setup("pastbyte"));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    eck_put_events("onE\ntwo\n", 8u);
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "aside=1") != NULL);
}

static void test_sixth_history_refused(ctest_t *test) {
    char data[4];
    size_t len = 0;
    static ec_options give_opts;
    static ec_options take_opts;
    CHECK(test, eck_setup("sixth"));
    for (int32_t idx = 0; idx < 6; idx++) {
        (void)snprintf(data, sizeof data, "%d\n", idx);
        eck_put_events(data, 2u);
        eck_init_opts(&give_opts, eck_src, true);
        eck_init_opts(&take_opts, eck_home, false);
        take_opts.now_s = ECK_NOW_S + idx * 10;
        CHECK_EQ_I64(test, eck_run_pair(&give_opts, &take_opts), EC_DONE);
    }
    eck_put_events("last\n", 5u);
    CHECK_EQ_I64(test, eck_copy(true), EC_FAILED);
    CHECK(test, eck_read_copied(copied_buf, sizeof copied_buf, &len) && strcmp(copied_buf, "5\n") == 0);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "another history") != NULL);
}

static void test_secret_blob_held_counted(ctest_t *test) {
    char word[16];
    struct stat info;
    CHECK(test, eck_setup("secblob"));
    for (int32_t idx = 0; idx < 9; idx++) {
        (void)snprintf(word, sizeof word, "text %d", idx);
        CHECK(test, eck_add_blob(word, strlen(word), blob_hex));
    }
    CHECK(test, eck_add_blob("a secret-word here", 18u, blob_hex));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    (void)snprintf(aux_path, sizeof aux_path, "%s/blobs/%s", eck_home, blob_hex);
    CHECK(test, stat(aux_path, &info) != 0);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "blobs=9 new_blobs=9 held=1") != NULL);
}

static void test_secret_over_piece_edge(ctest_t *test) {
    CHECK(test, eck_setup("secedge"));
    memset(large_buf, 'x', 1400006u);
    memcpy(large_buf + 899995u, "secret-word", 11u);
    CHECK(test, eck_add_blob(large_buf, 1400006u, blob_hex));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "held=1") != NULL);
}

static void test_secret_in_events_stops(ctest_t *test) {
    size_t len = 0;
    CHECK(test, eck_setup("secev"));
    CHECK_EQ_I64(test, eck_copy(true), EC_DONE);
    eck_put_events("one\ntwo\nsecret-word\n", 20u);
    CHECK_EQ_I64(test, eck_copy(true), EC_FAILED);
    CHECK(test, eck_read_copied(copied_buf, sizeof copied_buf, &len) && strcmp(copied_buf, "one\ntwo\n") == 0);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "the scan finds a secret") != NULL);
}

static void test_missing_scan_holds_all(ctest_t *test) {
    static ec_options give_opts;
    static ec_options take_opts;
    size_t len = 0;
    CHECK(test, eck_setup("noscan"));
    eck_init_opts(&give_opts, eck_src, false);
    eck_init_opts(&take_opts, eck_home, false);
    give_opts.scans[0] = "/nowhere/scan";
    give_opts.scan_count = 1u;
    CHECK_EQ_I64(test, eck_run_pair(&give_opts, &take_opts), EC_FAILED);
    CHECK(test, eck_read_copied(copied_buf, sizeof copied_buf, &len) && len == 0u);
}

static void test_bad_blob_digest_left_out(ctest_t *test) {
    char zeros[EC_HEX_BYTES];
    CHECK(test, eck_setup("baddig"));
    memset(zeros, '0', EC_BLOB_LEN);
    zeros[EC_BLOB_LEN] = '\0';
    CHECK(test, eck_add_named_blob(zeros, "half", 4u));
    CHECK_EQ_I64(test, eck_copy(true), EC_FAILED);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "odd=1") != NULL);
}

static void test_unreadable_blob_odd(ctest_t *test) {
    CHECK(test, eck_setup("unread"));
    CHECK(test, eck_add_blob("text", 4u, blob_hex));
    (void)snprintf(aux_path, sizeof aux_path, "%s/blobs/%s", eck_src, blob_hex);
    CHECK_EQ_I64(test, chmod(aux_path, 0), 0);
    int32_t code = eck_copy(true);
    (void)chmod(aux_path, 0600);
    CHECK_EQ_I64(test, code, EC_FAILED);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "odd=1") != NULL);
}

static void test_bytes_change_during_proof(ctest_t *test) {
    static ec_options give_opts;
    static ec_options take_opts;
    size_t len = 0;
    CHECK(test, eck_setup("swap"));
    eck_put_events("one\ntw", 6u);
    (void)tk_join_path(eck_room, "swap", aux_path, sizeof aux_path);
    (void)snprintf(script_buf, sizeof script_buf,
                   "#!/bin/sh\nprintf 'one\\nsecret-word\\n' > '%s/events.raw'\nexec '%s' \"$1\"\n", eck_src, eck_prove);
    eck_put_script(aux_path, script_buf);
    eck_init_opts(&give_opts, eck_src, true);
    eck_init_opts(&take_opts, eck_home, false);
    give_opts.prove = aux_path;
    CHECK_EQ_I64(test, eck_run_pair(&give_opts, &take_opts), EC_DONE);
    CHECK(test, eck_read_copied(copied_buf, sizeof copied_buf, &len) && strcmp(copied_buf, "one\ntw") == 0);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "proof=alone") != NULL);
}

static void test_source_grows_during_proof(ctest_t *test) {
    CHECK(test, eck_setup("grow"));
    (void)snprintf(script_buf, sizeof script_buf,
                   "#!/bin/sh\nprintf 'more\\n' >> '%s/events.raw'\nexec '%s' \"$1\"\n", eck_src, eck_prove);
    (void)tk_join_path(eck_room, "grow", aux_path, sizeof aux_path);
    eck_put_script(aux_path, script_buf);
    static ec_options give_opts;
    static ec_options take_opts;
    eck_init_opts(&give_opts, eck_src, true);
    eck_init_opts(&take_opts, eck_home, false);
    give_opts.prove = aux_path;
    take_opts.prove = aux_path;
    CHECK_EQ_I64(test, eck_run_pair(&give_opts, &take_opts), EC_DONE);
    CHECK(test, eck_read_status(eck_buf, sizeof eck_buf) && strstr(eck_buf, "proof=same records=2 ") != NULL);
}

CTEST_SUITE(
    "eventcopy",
    {"first_copy_proves_itself", test_first_copy_proves_itself},
    {"second_copy_only_new", test_second_copy_only_new},
    {"nothing_new_is_good", test_nothing_new_is_good},
    {"unfinished_end_replaced", test_unfinished_end_replaced},
    {"another_history_kept_aside", test_another_history_kept_aside},
    {"changed_past_byte_aside", test_changed_past_byte_aside},
    {"sixth_history_refused", test_sixth_history_refused},
    {"secret_blob_held_counted", test_secret_blob_held_counted},
    {"secret_over_piece_edge", test_secret_over_piece_edge},
    {"secret_in_events_stops", test_secret_in_events_stops},
    {"missing_scan_holds_all", test_missing_scan_holds_all},
    {"bad_blob_digest_left_out", test_bad_blob_digest_left_out},
    {"unreadable_blob_odd", test_unreadable_blob_odd},
    {"bytes_change_during_proof", test_bytes_change_during_proof},
    {"source_grows_during_proof", test_source_grows_during_proof})
