#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "apps/factory/scan/scan.h"
#include "apps/factory/scan/scan_files.h"
#include "ctest/ctest.h"

enum { ROOT_BYTES = 256, PATH_BYTES = 320, WORDS_MAX = 5, BIG_LINE = 64 };
enum { KEY, WITH, WITHOUT, REPORT, WRAPPED, PATCH_LIKE, JSON_LIKE, EMPTY, BAD_KEY, BIG, FILES };

extern char *mkdtemp(char *template_name);

static const char *const names[FILES] = {"key", "with", "without", "report", "wrapped", "patch-like", "json-like", "empty", "bad-key", "big"};
static const char *const texts[FILES] = {
    "{\"made-up\":\"made-up-opaque-token-0123456789\"}\n", "say {\"made-up\":\"made-up-opaque-token-0123456789\"} here\n",
    "nothing here\n", "{\"title\":\"README\"}",
    "say {\"made-up\":\"made-up-op\n aque-token-0123456789\"} here\n", "diff --git a/one b/one\n+{\"made-up\":\"made-up-opaque-token-0123456789\"}\n",
    "{\"title\":\"made-up-opaque-token-0123456789\"}", "", "a key of many words\n", ""};
static char root[ROOT_BYTES];
static char paths[FILES][PATH_BYTES];
static char program[] = "factory-scan";
static char plain[] = "--plain";
static char missing[] = "/tmp/scan-plain-real-missing/none";

static bool make_file(uint32_t index) {
    FILE *file;
    (void)snprintf(paths[index], sizeof paths[index], "%s/%s", root, names[index]);
    file = fopen(paths[index], "w");
    if (file == NULL) return false;
    (void)fputs(texts[index], file);
    return fclose(file) == 0;
}

static bool make_big(uint32_t bytes) {
    static const char line[BIG_LINE + 1] = "a line of sixty-four bytes, so that a whole number of them fits\n";
    FILE *file = fopen(paths[BIG], "w");
    if (file == NULL) return false;
    for (uint32_t used = 0; used < bytes; used += BIG_LINE) (void)fwrite(line, 1u, bytes - used < BIG_LINE ? bytes - used : BIG_LINE, file);
    return fclose(file) == 0;
}

static bool make_files(void) {
    const char *base = getenv("TMPDIR");
    (void)snprintf(root, sizeof root, "%s/scan-plain-real-XXXXXX", base != NULL ? base : "/tmp");
    if (mkdtemp(root) == NULL) return false;
    for (uint32_t index = 0; index < FILES; index++) {
        if (!make_file(index)) return false;
    }
    return true;
}

static void remove_files(void) {
    for (uint32_t index = 0; index < FILES; index++) (void)unlink(paths[index]);
    (void)rmdir(root);
}

static uint8_t called(char *first, char *second, char *third, char *fourth) {
    char *words[WORDS_MAX] = {program, first, second, third, fourth};
    int32_t count = 1;
    while (count < WORDS_MAX && words[count] != NULL) count++;
    return scan_files(count, words);
}

static uint8_t looked(uint32_t index) {
    return called(paths[KEY], plain, paths[index], NULL);
}

static void t_the_table_of_calls(ctest_t *test) {
    CHECK(test, make_files());
    CHECK_EQ_U64(test, looked(WITH), SCAN_FOUND);
    CHECK_EQ_U64(test, looked(WITHOUT), SCAN_CLEAN);
    CHECK_EQ_U64(test, called(paths[KEY], plain, paths[WITHOUT], paths[WITHOUT]), SCAN_UNCHECKED);
    CHECK_EQ_U64(test, called(paths[KEY], plain, NULL, NULL), SCAN_UNCHECKED);
    CHECK_EQ_U64(test, called(paths[KEY], paths[WITHOUT], plain, NULL), SCAN_UNCHECKED);
    CHECK_EQ_U64(test, called(paths[KEY], paths[WITHOUT], paths[REPORT], plain), SCAN_UNCHECKED);
    CHECK_EQ_U64(test, called(paths[KEY], paths[WITHOUT], NULL, NULL), SCAN_UNCHECKED);
    CHECK_EQ_U64(test, called(paths[KEY], paths[WITH], NULL, NULL), SCAN_UNCHECKED);
    CHECK_EQ_U64(test, called(paths[KEY], paths[WITHOUT], paths[REPORT], NULL), SCAN_CLEAN);
    CHECK_EQ_U64(test, called(paths[KEY], paths[WITH], paths[REPORT], NULL), SCAN_FOUND);
    remove_files();
}

static void t_a_plain_file_is_looked_at_as_it_is(ctest_t *test) {
    CHECK(test, make_files());
    CHECK_EQ_U64(test, looked(WRAPPED), SCAN_FOUND);
    CHECK_EQ_U64(test, looked(PATCH_LIKE), SCAN_FOUND);
    CHECK_EQ_U64(test, looked(JSON_LIKE), SCAN_FOUND);
    CHECK_EQ_U64(test, looked(REPORT), SCAN_CLEAN);
    remove_files();
}

static void t_what_cannot_be_looked_at_is_not_clean(ctest_t *test) {
    CHECK(test, make_files());
    CHECK_EQ_U64(test, called(paths[KEY], plain, missing, NULL), SCAN_UNCHECKED);
    CHECK_EQ_U64(test, called(paths[KEY], plain, root, NULL), SCAN_UNCHECKED);
    CHECK_EQ_U64(test, looked(EMPTY), SCAN_UNCHECKED);
    CHECK_EQ_U64(test, called(missing, plain, paths[WITHOUT], NULL), SCAN_UNCHECKED);
    CHECK_EQ_U64(test, called(paths[BAD_KEY], plain, paths[WITHOUT], NULL), SCAN_UNCHECKED);
    CHECK(test, make_big(SCAN_BYTES_MAX - 1u));
    CHECK_EQ_U64(test, looked(BIG), SCAN_CLEAN);
    CHECK(test, make_big(SCAN_BYTES_MAX));
    CHECK_EQ_U64(test, looked(BIG), SCAN_UNCHECKED);
    remove_files();
}

CTEST_SUITE("scan_plain_real", {"the_table_of_calls", t_the_table_of_calls},
            {"a_plain_file_is_looked_at_as_it_is", t_a_plain_file_is_looked_at_as_it_is},
            {"what_cannot_be_looked_at_is_not_clean", t_what_cannot_be_looked_at_is_not_clean})
