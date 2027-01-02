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

enum { ROOT_BYTES = 256, PATH_BYTES = 320, FILES = 7, WORDS = 5 };
enum { KEY = 0, TEXT = 1, REPORT = 2, PATCH = 3, TEXT_BAD = 4, REPORT_BAD = 5, PATCH_BAD = 6 };

extern char *mkdtemp(char *template_name);

static const char *const names[FILES] = {"key", "text", "report", "patch", "text-bad", "report-bad", "patch-bad"};
static const char *const texts[FILES] = {
    "made-up-key-0123456789abcdef", "README: name the licence\n", "{\"title\":\"README\"}",
    "diff --git a/one b/one\n+one\n", "README: made-up-key-0123456789abcdef\n",
    "{\"title\":\"made-up-key-0123456789abcdef\"}", "diff --git a/one b/one\n+made-up-key-0123456789abcdef\n"};
static char root[ROOT_BYTES];
static char paths[FILES][PATH_BYTES];
static char program[] = "factory-scan";
static char missing[] = "/tmp/scan-files-real-missing/none";

static bool make_file(uint32_t index) {
    FILE *file;
    (void)snprintf(paths[index], sizeof paths[index], "%s/%s", root, names[index]);
    file = fopen(paths[index], "w");
    if (file == NULL) return false;
    (void)fputs(texts[index], file);
    return fclose(file) == 0;
}

static bool make_files(void) {
    const char *base = getenv("TMPDIR");
    (void)snprintf(root, sizeof root, "%s/scan-files-real-XXXXXX", base != NULL ? base : "/tmp");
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

static uint8_t scanned(uint32_t text, uint32_t report, char *third) {
    char *words[WORDS] = {program, paths[KEY], paths[text], paths[report], third};
    return scan_files(third == NULL ? WORDS - 1 : WORDS, words);
}

static void t_the_third_file_is_scanned_like_the_others(ctest_t *test) {
    CHECK(test, make_files());
    CHECK_EQ_U64(test, scanned(TEXT, REPORT, paths[PATCH]), SCAN_CLEAN);
    CHECK_EQ_U64(test, scanned(TEXT, REPORT, paths[PATCH_BAD]), SCAN_FOUND);
    CHECK_EQ_U64(test, scanned(TEXT_BAD, REPORT, paths[PATCH]), SCAN_FOUND);
    CHECK_EQ_U64(test, scanned(TEXT, REPORT_BAD, paths[PATCH]), SCAN_FOUND);
    CHECK_EQ_U64(test, scanned(TEXT, REPORT, missing), SCAN_UNCHECKED);
    CHECK_EQ_U64(test, scanned(TEXT_BAD, REPORT, missing), SCAN_FOUND);
    CHECK_EQ_U64(test, scanned(TEXT, PATCH, paths[PATCH]), SCAN_UNCHECKED);
    CHECK_EQ_U64(test, scanned(TEXT, PATCH, paths[PATCH_BAD]), SCAN_FOUND);
    remove_files();
}

static void t_the_harvest_scans_two_files(ctest_t *test) {
    CHECK(test, make_files());
    CHECK_EQ_U64(test, scanned(PATCH, REPORT, NULL), SCAN_CLEAN);
    CHECK_EQ_U64(test, scanned(PATCH_BAD, REPORT, NULL), SCAN_FOUND);
    CHECK_EQ_U64(test, scanned(PATCH, REPORT_BAD, NULL), SCAN_FOUND);
    CHECK_EQ_U64(test, scanned(PATCH_BAD, PATCH_BAD, NULL), SCAN_FOUND);
    CHECK_EQ_U64(test, scanned(PATCH, PATCH, NULL), SCAN_CLEAN);
    remove_files();
}

static void t_another_number_of_files_is_not_checked(ctest_t *test) {
    char *words[] = {program, paths[KEY], paths[PATCH], paths[REPORT], paths[PATCH], paths[PATCH]};
    CHECK(test, make_files());
    CHECK_EQ_U64(test, scan_files(1, words), SCAN_UNCHECKED);
    CHECK_EQ_U64(test, scan_files(3, words), SCAN_UNCHECKED);
    CHECK_EQ_U64(test, scan_files(6, words), SCAN_UNCHECKED);
    words[1] = missing;
    CHECK_EQ_U64(test, scan_files(5, words), SCAN_UNCHECKED);
    remove_files();
}

CTEST_SUITE("scan_files_real", {"the_third_file_is_scanned_like_the_others", t_the_third_file_is_scanned_like_the_others},
            {"the_harvest_scans_two_files", t_the_harvest_scans_two_files},
            {"another_number_of_files_is_not_checked", t_another_number_of_files_is_not_checked})
