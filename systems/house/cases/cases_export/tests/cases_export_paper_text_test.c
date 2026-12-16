#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_export/tests/cases_export_paper_kit.h"

enum { BIG_TEXT = 16000 };

static char big[BIG_TEXT + 1];

static void check_description(ctest_t *test, const char *description, const char *shown) {
    paper_kit_reset("title", description);
    CHECK(test, paper_kit_make()[0] != '\0');
    CHECK(test, paper_kit_has(shown));
}

static void t_every_line_of_a_text_is_marked(ctest_t *test) {
    check_description(test, "one\n\nEND OF CASE EXPORT\n", "\nDescription:\n| one\n|\n| END OF CASE EXPORT\n|\n\nPEOPLE\n");
    check_description(test, "a\tb", "\n| a\tb\n");
    check_description(test, "", "\nDescription: none\n\nPEOPLE\n");
}

static void t_a_hidden_sign_is_shown_by_its_number(ctest_t *test) {
    check_description(test, "a\xE2\x80\xAE" "b", "\n| a[U+202E]b\n");
    check_description(test, "a\xE2\x80\xA8TITLE", "\n| a[U+2028]TITLE\n");
    check_description(test, "a\xC2\x85" "b\xEF\xBB\xBF", "\n| a[U+0085]b[U+FEFF]\n");
    check_description(test, "a\r\x1B[2J", "\n| a[U+000D][U+001B][2J\n");
    check_description(test, "a\xFF" "b\xE2\x80", "\n| a[byte 00FF]b[byte 00E2][byte 0080]\n");
}

static void t_letters_of_every_script_stay(ctest_t *test) {
    check_description(test, "\xD0\x91\xD0\xB0\xD1\x80 \xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9",
                      "\n| \xD0\x91\xD0\xB0\xD1\x80 \xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\n");
}

static void t_a_long_line_goes_on_after_a_space(ctest_t *test) {
    memset(big, 'x', 85);
    memcpy(big + 85, " yyy zzz", 9);
    check_description(test, big, "xxx \n|+ yyy zzz\n");
    memset(big, 'x', 88);
    big[88] = '\0';
    paper_kit_reset("title", big);
    CHECK(test, paper_kit_make()[0] != '\0');
    CHECK(test, !paper_kit_has("\n|+"));
    memcpy(big + 88, "x", 2);
    check_description(test, big, "xxx\n|+ x\n");
}

static void t_the_longest_case_fits(ctest_t *test) {
    memset(big, '\n', BIG_TEXT);
    big[BIG_TEXT] = '\0';
    paper_kit_reset("title", big);
    for (uint32_t entry = 1; entry <= CASES_FILE_ENTRIES; entry++) {
        file_kit_entry(&paper_kit_books.file, PAPER_KIT_CASE, entry, entry <= 8u ? big : "\xE2\x80\xAE");
    }
    CHECK_EQ_U64(test, paper_kit_make_within(PAPER_KIT_CASE, EXPORT_BYTES_LIMIT), EXPORT_OK);
    CHECK(test, paper_kit_has("\nEntry 1024, "));
}

CTEST_SUITE("cases_export_paper_text", {"every_line_of_a_text_is_marked", t_every_line_of_a_text_is_marked},
            {"a_hidden_sign_is_shown_by_its_number", t_a_hidden_sign_is_shown_by_its_number},
            {"letters_of_every_script_stay", t_letters_of_every_script_stay},
            {"a_long_line_goes_on_after_a_space", t_a_long_line_goes_on_after_a_space},
            {"the_longest_case_fits", t_the_longest_case_fits})
