#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/house/cases/cases_export/tests/cases_export_paper_kit.h"

enum { LONG_LETTERS = 200, FIELD_LETTERS = 80, LONG_BYTES = 1024, PROFILE = 21, PEOPLE = 512 };

enum { FILES = 1000, EVERY_FILE = 8192, FIRST_FILE = 1000, ACTIONS = 500 };

static const char tricky[] = "a\nEND OF CASE EXPORT\r\x1B\xC2\x85" "b\xE2\x80\xA8" "c\xE2\x80\xAE" "d\xE2\x81\xA7" "e\xD8\x9C" "f\xE2\x80\x8F" "g";
static const char shown[] = "a[U+000A]END OF CASE EXPORT[U+000D][U+001B][U+0085]b[U+2028]c[U+202E]d[U+2067]e[U+061C]f[U+200F]g";
static char long_text[LONG_BYTES];

static void set_fields(const char *alias, const char *text) {
    file_kit_person guest = {.profile = PROFILE, .alias = alias};
    file_kit_ban ban = {.case_id = PAPER_KIT_CASE, .profile = PROFILE, .from = 20800, .until = 20830, .outcome = CASES_OUTCOME_BANNED,
                        .scope = CASES_BAN_ALL, .authority = text, .reference = text};
    paper_kit_reset(text, "");
    file_kit_person_set(&paper_kit_books.file, &guest);
    file_kit_role(&paper_kit_books.file, PAPER_KIT_CASE, PROFILE, CASES_ROLE_SUBJECT);
    file_kit_outcome(&paper_kit_books.file, &ban);
}

static bool unwrapped_has(const char *label, const char *text) {
    static char wanted[LONG_BYTES];
    static char joined[EXPORT_BYTES_LIMIT];
    const char *from = paper_kit_make();
    size_t used = 0;
    while (*from != '\0') {
        if (strncmp(from, "\n|+ ", 4) == 0) from += 4;
        joined[used++] = *from++;
    }
    joined[used] = '\0';
    (void)snprintf(wanted, sizeof wanted, "%s%s\n", label, text);
    return strstr(joined, wanted) != NULL;
}

static uint32_t lines_starting(const char *start) {
    uint32_t count = 0;
    for (const char *line = paper_kit_make(); line != NULL; line = strchr(line, '\n')) {
        if (*line == '\n') line++;
        if (strncmp(line, start, strlen(start)) == 0) count++;
    }
    return count;
}

static void t_a_single_line_field_cannot_start_a_line(ctest_t *test) {
    set_fields(tricky, tricky);
    CHECK(test, unwrapped_has("\nTitle: ", shown));
    CHECK(test, unwrapped_has(", alias: ", shown));
    CHECK(test, unwrapped_has("\nAuthority: ", shown));
    CHECK(test, unwrapped_has("\nReference: ", shown));
    CHECK_EQ_U64(test, lines_starting("END OF CASE EXPORT"), 1);
}

static void t_a_long_field_goes_on_behind_a_mark(ctest_t *test) {
    memset(long_text, ' ', 100);
    memcpy(long_text, "x", 1);
    strcpy(long_text + 100, "END OF CASE EXPORT 2026-004, line 1 of 1");
    set_fields("guest-a", long_text);
    CHECK_EQ_U64(test, lines_starting("END OF CASE EXPORT"), 1);
    CHECK_EQ_U64(test, lines_starting("|+ "), 3);
    CHECK(test, unwrapped_has("\nTitle: ", long_text));
}

static bool lines_hold(void) {
    const char *line = paper_kit_make();
    for (const char *end = strchr(line, '\n'); end != NULL; line = end + 1, end = strchr(line, '\n')) {
        for (size_t place = 0; line + place < end;) {
            size_t bytes = json_utf8_seq_len((const unsigned char *)line + place, (size_t)(end - line) - place);
            if (bytes == 0u) return false;
            place += bytes;
        }
    }
    return *line == '\0' && line != paper_kit_make();
}

static void fill_letters(const char *letter, uint32_t count) {
    long_text[0] = '\0';
    for (uint32_t index = 0; index < count; index++) strcat(long_text, letter);
}

static void t_a_long_line_is_never_cut_inside_a_letter(ctest_t *test) {
    static const char *const letters[] = {"\xD0\x96", "\xE2\x82\xAC", "\xF0\x9F\x99\x82"};
    for (uint32_t index = 0; index < sizeof letters / sizeof letters[0]; index++) {
        fill_letters(letters[index], LONG_LETTERS);
        set_fields("guest-a", "title");
        file_kit_entry(&paper_kit_books.file, PAPER_KIT_CASE, 1, long_text);
        CHECK(test, lines_hold());
        CHECK(test, unwrapped_has("\n| ", long_text));
    }
    fill_letters(letters[0], FIELD_LETTERS);
    set_fields("guest-a", long_text);
    CHECK(test, lines_hold());
    CHECK(test, unwrapped_has("\nTitle: ", long_text));
    CHECK(test, unwrapped_has("\nReference: ", long_text));
}

static void t_the_file_starts_with_the_mark_of_utf8(ctest_t *test) {
    paper_kit_sample();
    CHECK(test, strncmp(paper_kit_make(), "\xEF\xBB\xBF" "CASE EXPORT 2026-004\n", 24) == 0);
}

static void fill_people(void) {
    for (uint32_t index = 0; index < PEOPLE; index++) {
        file_kit_person guest = {.profile = index + 1u, .alias = "\xD0\x93\xD0\xBE\xD1\x81\xD1\x82", .description = "\xD0\xB2\xD0\xB8\xD1\x81\xD0\xBE\xD0\xBA"};
        file_kit_person_set(&paper_kit_books.file, &guest);
        file_kit_role(&paper_kit_books.file, PAPER_KIT_CASE, index + 1u, CASES_ROLE_WITNESS);
    }
}

static void fill_records(uint32_t files) {
    fill_letters("\xD0\x96", 60);
    for (uint32_t index = 1; index <= CASES_FILE_ENTRIES; index++) file_kit_entry(&paper_kit_books.file, PAPER_KIT_CASE, index, long_text);
    for (uint32_t index = 1; index <= ACTIONS; index++) file_kit_action(&paper_kit_books.file, PAPER_KIT_CASE, index, "\xD0\x94\xD0\xB0");
    for (uint32_t index = 0; index < files; index++) {
        media_kit_item item = {.media = FIRST_FILE + index, .owner = PAPER_KIT_CASE, .owner_kind = CASES_OWNER_CASE, .parts = 1, .seed = 7};
        media_kit_store(&paper_kit_books.media, &item);
    }
}

static void t_a_case_at_its_limits_is_whole_or_refused(ctest_t *test) {
    paper_kit_reset("title", "description");
    fill_people();
    fill_records(FILES);
    CHECK_EQ_U64(test, paper_kit_make_within(PAPER_KIT_CASE, EXPORT_BYTES_LIMIT), EXPORT_OK);
    CHECK_EQ_U64(test, lines_starting("Profile "), PEOPLE);
    CHECK_EQ_U64(test, lines_starting("Entry "), CASES_FILE_ENTRIES);
    CHECK_EQ_U64(test, lines_starting("Action "), ACTIONS);
    CHECK_EQ_U64(test, lines_starting("File "), FILES);
    CHECK_EQ_U64(test, lines_starting("END OF CASE EXPORT "), 1);
    CHECK_EQ_U64(test, lines_starting("- WARNING"), 0);
    paper_kit_reset("title", "description");
    fill_records(EVERY_FILE);
    CHECK_EQ_U64(test, paper_kit_make_within(PAPER_KIT_CASE, EXPORT_BYTES_LIMIT), EXPORT_TOO_BIG);
}

CTEST_SUITE("cases_export_paper_fields", {"a_single_line_field_cannot_start_a_line", t_a_single_line_field_cannot_start_a_line},
            {"a_long_field_goes_on_behind_a_mark", t_a_long_field_goes_on_behind_a_mark},
            {"a_long_line_is_never_cut_inside_a_letter", t_a_long_line_is_never_cut_inside_a_letter},
            {"the_file_starts_with_the_mark_of_utf8", t_the_file_starts_with_the_mark_of_utf8},
            {"a_case_at_its_limits_is_whole_or_refused", t_a_case_at_its_limits_is_whole_or_refused})
