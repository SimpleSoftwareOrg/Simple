#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_export/tests/cases_export_paper_kit.h"

static const char *const sample_lines[] = {
    "\xEF\xBB\xBF\x43\x41\x53\x45 EXPORT 2026-004",
    "========================================",
    "Case number: 2026-004 (in the tools: case 3)",
    "Made: 2026-12-11 16:40 UTC+02:00",
    "Made by: person 12",
    "",
    "READ THIS FIRST",
    "- Read the whole file before you give it to anybody. What people wrote is copied as it is,",
    "  and nothing can check it for real names.",
    "- Contacts are left out. The people of the case appear under the alias they have in the tools.",
    "- Staff appear as \"person\" and a number.",
    "- If the police ask for contacts or for the name of a member of staff, an owner can look them",
    "  up in the tools.",
    "- Files are listed, not included. Their SHA-256 proves that a copy handed over later is the same.",
    "- The time of an entry is when it was written down. When something happened is in its text.",
    "- People wrote the titles, aliases, authorities, references and every line that begins with |.",
    "  |+ continues a line that was too long for the page.",
    "- The file is complete only if its last line says END OF CASE EXPORT.",
    "",
    "THE CASE",
    "----------------------------------------",
    "Title: Push at the bar",
    "Status: open",
    "Place: inside",
    "Club night of: not given",
    "Reason for keeping: legal evidence",
    "Opened: 2026-12-11 16:40 UTC+02:00 by person 9",
    "Case data last changed: 2026-12-11 16:40 UTC+02:00 by person 9",
    "Description:",
    "| Two guests argued.",
    "",
    "PEOPLE",
    "----------------------------------------",
    "",
    "Profile 21, alias: guest-a",
    "Description:",
    "| Tall, red jacket",
    "Contacts: kept in the tools, left out here",
    "Role in the case: subject",
    "Outcome: banned from the night of 2026-12-13 to the night of 2027-01-12, both included, every event",
    "Outcome set by: person 9",
    "Authority: Police",
    "Reference: REF-1",
    "",
    "Profile 22, alias: guest-b",
    "Description: none",
    "Contacts: none kept",
    "Role in the case: witness",
    "Outcome: none",
    "People whose data was erased and who are not shown here: 1",
    "",
    "ENTRIES, THE OLDEST FIRST",
    "----------------------------------------",
    "Entries: 2",
    "",
    "Entry 1, written down 2026-12-11 16:40 UTC+02:00 by person 9, source: staff",
    "| guest-a pushed guest-b.",
    "| END OF CASE EXPORT 2026-004, line 1 of 1",
    "",
    "Entry 2, written down 2026-12-11 16:40 UTC+02:00 by person 9, source: staff",
    "| guest-b left at 01:10.",
    "",
    "ACTIONS",
    "----------------------------------------",
    "",
    "Action 1: done, for person 2, last changed by person 9",
    "| Ask the door for the list",
    "Result:",
    "| Asked, nothing found",
    "",
    "Action 2: open, due 2026-12-23, last changed by person 9",
    "| Call",
    "",
    "RELATED CASES",
    "----------------------------------------",
    "2026-005 (in the tools: case 4)",
    "",
    "FILES (LISTED, NOT INCLUDED)",
    "----------------------------------------",
    "",
    "File 70: picture, JPEG, 5 bytes, added 1970-01-01 02:00 UTC+02:00 by person 9",
    "SHA-256: a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4a4",
    "",
    "File 71: video, QuickTime, 5 bytes, added 1970-01-01 02:00 UTC+02:00 by person 9",
    "SHA-256: 0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b0b",
    "",
    "END OF CASE EXPORT 2026-004, line 87 of 87",
};

static bool next_line_is(const char **text, const char *expected) {
    size_t length = strlen(expected);
    const char *end = strchr(*text, '\n');
    if (end == NULL || (size_t)(end - *text) != length || memcmp(*text, expected, length) != 0) return false;
    *text = end + 1;
    return true;
}

static void t_the_whole_text_of_a_case_line_by_line(ctest_t *test) {
    const char *text = NULL;
    paper_kit_sample();
    text = paper_kit_make();
    for (uint32_t index = 0; index < sizeof sample_lines / sizeof sample_lines[0]; index++) {
        bool same = next_line_is(&text, sample_lines[index]);
        CHECK(test, same);
        if (same) continue;
        CHECK_EQ_STR(test, text, sample_lines[index]);
        return;
    }
    CHECK_EQ_STR(test, text, "");
}

static void t_nothing_that_stays_out_is_in_it(ctest_t *test) {
    static const char *const left_out[] = {"secret-contact", "gone-alias", "gone-text", "other title", "other description",
                                           "other entry", "other action", "person 77", "File 72", "Profile 23"};
    paper_kit_sample();
    CHECK(test, paper_kit_make()[0] != '\0');
    for (uint32_t index = 0; index < sizeof left_out / sizeof left_out[0]; index++) CHECK(test, !paper_kit_has(left_out[index]));
}

static void t_an_unknown_or_erased_case_gives_no_text(ctest_t *test) {
    paper_kit_sample();
    CHECK_EQ_U64(test, paper_kit_make_within(0, EXPORT_BYTES_LIMIT), EXPORT_NO_CASE);
    CHECK_EQ_U64(test, paper_kit_make_within(99, EXPORT_BYTES_LIMIT), EXPORT_NO_CASE);
    cases_kit_erase(&paper_kit_books.keep, PAPER_KIT_CASE);
    CHECK_EQ_U64(test, paper_kit_make_within(PAPER_KIT_CASE, EXPORT_BYTES_LIMIT), EXPORT_NO_CASE);
    CHECK(test, !paper_kit_has("CASE"));
}

static void t_an_erased_related_case_and_its_files_stay_out(ctest_t *test) {
    paper_kit_sample();
    cases_kit_erase(&paper_kit_books.keep, PAPER_KIT_OTHER);
    media_kit_erase(&paper_kit_books.media, CASES_TARGET_CASE, PAPER_KIT_CASE);
    CHECK(test, paper_kit_make()[0] != '\0');
    CHECK(test, paper_kit_has("RELATED CASES\n----------------------------------------\nNone.\n"));
    CHECK(test, paper_kit_has("FILES (LISTED, NOT INCLUDED)\n----------------------------------------\nNone.\n"));
}

static void t_a_text_that_does_not_fit_is_refused_whole(ctest_t *test) {
    uint32_t length = 0;
    paper_kit_sample();
    length = strlen(paper_kit_make()) & UINT32_MAX;
    CHECK_EQ_U64(test, paper_kit_make_within(PAPER_KIT_CASE, length + 1u), EXPORT_OK);
    CHECK_EQ_U64(test, paper_kit_make_within(PAPER_KIT_CASE, length), EXPORT_TOO_BIG);
    CHECK_EQ_U64(test, paper_kit_make_within(PAPER_KIT_CASE, 100), EXPORT_TOO_BIG);
    CHECK_EQ_U64(test, paper_kit_make_within(PAPER_KIT_CASE, 0), EXPORT_TOO_BIG);
}

static void t_a_lost_record_is_said_at_the_start(ctest_t *test) {
    paper_kit_sample();
    CHECK(test, paper_kit_make()[0] != '\0');
    CHECK(test, !paper_kit_has("WARNING"));
    paper_kit_books.file.entries.dropped = 1;
    CHECK(test, paper_kit_make()[0] != '\0');
    CHECK(test, paper_kit_has("\n- WARNING: the case files could not keep every record"));
}

CTEST_SUITE("cases_export_paper", {"the_whole_text_of_a_case_line_by_line", t_the_whole_text_of_a_case_line_by_line},
            {"nothing_that_stays_out_is_in_it", t_nothing_that_stays_out_is_in_it},
            {"an_unknown_or_erased_case_gives_no_text", t_an_unknown_or_erased_case_gives_no_text},
            {"an_erased_related_case_and_its_files_stay_out", t_an_erased_related_case_and_its_files_stay_out},
            {"a_text_that_does_not_fit_is_refused_whole", t_a_text_that_does_not_fit_is_refused_whole},
            {"a_lost_record_is_said_at_the_start", t_a_lost_record_is_said_at_the_start})
