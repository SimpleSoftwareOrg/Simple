#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "apps/fleet/list/tests/listkit.h"
#include "ctest/ctest.h"

enum { PATH_BYTES = 320, TORN_BYTES = 24 };

extern FILE *fmemopen(void *room, size_t bytes, const char *mode);
extern char *mkdtemp(char *template_name);
extern int symlink(const char *target, const char *link_path);

static char program[] = "fleetlist";
static char folder[PATH_BYTES];
static char path[PATH_BYTES];
static char output[LISTKIT_TEXT_BYTES];
static char errors[LISTKIT_TEXT_BYTES];
static fleetlist list;
static listkit_text expected;
static listkit_file log_file;

static bool put_log(const char *name) {
    FILE *file;
    (void)snprintf(path, sizeof path, "%s/%s", folder, name);
    file = fopen(path, "wb");
    if (file == NULL) return false;
    (void)fwrite(log_file.bytes, 1, log_file.length, file);
    return fclose(file) == 0;
}

static bool make_folder(void) {
    const char *base = getenv("TMPDIR");
    (void)snprintf(folder, sizeof folder, "%s/fleetlist-main-XXXXXX", base != NULL ? base : "/tmp");
    return mkdtemp(folder) != NULL;
}

static void remove_folder(void) {
    (void)unlink(path);
    (void)rmdir(folder);
}

static void take_text(FILE *file, char *text) {
    size_t length;
    rewind(file);
    length = fread(text, 1, LISTKIT_TEXT_BYTES - 1, file);
    text[length] = '\0';
    (void)fclose(file);
}

static int32_t call(int32_t count, char *directory) {
    char *words[] = {program, directory, NULL};
    FILE *said = fmemopen(NULL, LISTKIT_TEXT_BYTES, "w+");
    FILE *wrong = fmemopen(NULL, LISTKIT_TEXT_BYTES, "w+");
    int32_t result;
    if (said == NULL || wrong == NULL) return -1;
    result = fleetlist_main(count, words, said, wrong);
    take_text(said, output);
    take_text(wrong, errors);
    return result;
}

static void t_the_program_lists_a_folder_and_says_a_torn_end(ctest_t *test) {
    CHECK(test, listkit_write_log() && listkit_read(&log_file) && make_folder() && put_log("events.raw"));
    CHECK_EQ_I64(test, listkit_list(&list, &expected), FLEETLIST_OK);
    CHECK_EQ_I64(test, call(2, folder), FLEETLIST_OK);
    CHECK_EQ_STR(test, output, expected.text);
    CHECK_EQ_STR(test, errors, "");
    log_file.length += TORN_BYTES;
    CHECK(test, put_log("events.raw"));
    CHECK_EQ_I64(test, call(2, folder), FLEETLIST_OK);
    CHECK_EQ_STR(test, output, expected.text);
    CHECK_EQ_STR(test, errors, "fleetlist: torn end: 24 bytes after the last whole group are not listed\n");
    remove_folder();
}

static void t_a_missing_folder_is_not_made(ctest_t *test) {
    CHECK(test, make_folder());
    CHECK_EQ_I64(test, call(2, folder), FLEETLIST_MISSING);
    CHECK_EQ_I64(test, rmdir(folder), 0);
    CHECK_EQ_I64(test, call(2, folder), FLEETLIST_MISSING);
    CHECK_EQ_STR(test, errors, "fleetlist: no folder of that name, or no events.raw in it\n");
    CHECK(test, access(folder, F_OK) != 0);
}

static void t_a_file_that_cannot_be_read_is_an_error(ctest_t *test) {
    CHECK(test, make_folder());
    (void)snprintf(path, sizeof path, "%s/%s", folder, "events.raw");
    CHECK_EQ_I64(test, symlink("events.raw", path), 0);
    CHECK_EQ_I64(test, call(2, folder), FLEETLIST_READ);
    CHECK_EQ_STR(test, errors, "fleetlist: the folder or its events.raw cannot be read\n");
    remove_folder();
}

static void t_a_folder_that_cannot_be_opened_is_not_called_missing(ctest_t *test) {
    CHECK(test, listkit_write_log() && listkit_read(&log_file) && make_folder() && put_log("events.raw"));
    CHECK_EQ_I64(test, call(2, path), FLEETLIST_READ);
    CHECK_EQ_STR(test, output, "");
    CHECK_EQ_STR(test, errors, "fleetlist: the folder or its events.raw cannot be read\n");
    remove_folder();
}

static void t_an_empty_name_is_a_missing_folder(ctest_t *test) {
    char empty[] = "";
    CHECK_EQ_I64(test, call(2, empty), FLEETLIST_MISSING);
}

static void t_wrong_words_are_an_error(ctest_t *test) {
    CHECK_EQ_I64(test, call(1, NULL), FLEETLIST_USAGE);
    CHECK_EQ_STR(test, errors, "fleetlist: usage: fleetlist DIR\n");
    CHECK_EQ_I64(test, call(3, folder), FLEETLIST_USAGE);
}

static void t_a_full_disk_under_the_list_is_an_error(ctest_t *test) {
    char *words[] = {program, folder, NULL};
    FILE *full = fopen("/dev/full", "w");
    CHECK(test, listkit_write_log() && listkit_read(&log_file) && make_folder() && put_log("events.raw"));
    CHECK(test, full != NULL);
    if (full != NULL) CHECK_EQ_I64(test, fleetlist_main(2, words, full, stderr), FLEETLIST_OUTPUT);
    if (full != NULL) (void)fclose(full);
    remove_folder();
}

CTEST_SUITE("fleetlist_main",
            {"the_program_lists_a_folder_and_says_a_torn_end", t_the_program_lists_a_folder_and_says_a_torn_end},
            {"a_missing_folder_is_not_made", t_a_missing_folder_is_not_made},
            {"a_file_that_cannot_be_read_is_an_error", t_a_file_that_cannot_be_read_is_an_error},
            {"a_folder_that_cannot_be_opened_is_not_called_missing", t_a_folder_that_cannot_be_opened_is_not_called_missing},
            {"an_empty_name_is_a_missing_folder", t_an_empty_name_is_a_missing_folder},
            {"wrong_words_are_an_error", t_wrong_words_are_an_error},
            {"a_full_disk_under_the_list_is_an_error", t_a_full_disk_under_the_list_is_an_error})
