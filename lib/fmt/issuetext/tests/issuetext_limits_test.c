#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/issuetext/tests/issuetext_kit.h"

static void t_lists_are_cut_and_counted(ctest_t *test) {
    const fmtissue *parts = fmtissue_kit_parts();
    CHECK(test, fmtissue_kit_many("## Done when\n", "- [ ] a\n", FMTISSUE_BOXES + 1, ""));
    CHECK_EQ_U64(test, parts->box_count, FMTISSUE_BOXES);
    CHECK_EQ_U64(test, parts->boxes_cut, 1);
    CHECK(test, fmtissue_kit_many("## Order\n", "- after #1\n", FMTISSUE_NUMBERS + 1, "Part of #7.\n"));
    CHECK_EQ_U64(test, parts->number_count, FMTISSUE_NUMBERS);
    CHECK_EQ_U64(test, parts->numbers_cut, 1);
    CHECK_EQ_U64(test, parts->parent.number, 7);
    CHECK(test, fmtissue_kit_many("", "## Other\n", FMTISSUE_PIECES + 1, ""));
    CHECK_EQ_U64(test, parts->piece_count, FMTISSUE_PIECES);
    CHECK_EQ_U64(test, parts->pieces_cut, 1);
}

static void t_as_many_as_fit_are_not_cut(ctest_t *test) {
    const fmtissue *parts = fmtissue_kit_parts();
    CHECK(test, fmtissue_kit_many("## Done when\n", "- [ ] a\n", FMTISSUE_BOXES, ""));
    CHECK(test, parts->box_count == FMTISSUE_BOXES && parts->boxes_cut == 0);
    CHECK(test, fmtissue_kit_many("## Order\n", "- after #1\n", FMTISSUE_NUMBERS, ""));
    CHECK(test, parts->number_count == FMTISSUE_NUMBERS && parts->numbers_cut == 0);
    CHECK(test, fmtissue_kit_many("", "## Other\n", FMTISSUE_PIECES, ""));
    CHECK(test, parts->piece_count == FMTISSUE_PIECES && parts->pieces_cut == 0);
}

static void t_the_longest_text(ctest_t *test) {
    static const fmtissue nothing;
    const fmtissue *parts = fmtissue_kit_parts();
    CHECK(test, fmtissue_kit_many("", "a", FMTISSUE_BYTES, ""));
    CHECK_EQ_U64(test, parts->piece_count, 1);
    CHECK_EQ_U64(test, parts->pieces[0].place.length, FMTISSUE_BYTES);
    CHECK(test, !fmtissue_kit_many("", "a", FMTISSUE_BYTES + 1, ""));
    CHECK(test, memcmp(parts, &nothing, sizeof nothing) == 0);
}

static void t_nothing_gives_nothing(ctest_t *test) {
    static fmtissue parts;
    CHECK_EQ_STR(test, fmtissue_kit_told(""), "");
    CHECK_EQ_STR(test, fmtissue_kit_told(" \n\r\n"), "");
    CHECK(test, fmtissue_read((core_str_t){NULL, 0}, &parts));
    CHECK(test, !fmtissue_read((core_str_t){NULL, 1}, &parts));
    CHECK(test, !fmtissue_read((core_str_t){"a", 1}, NULL));
}

CTEST_SUITE("issuetext_limits", {"lists_are_cut_and_counted", t_lists_are_cut_and_counted},
            {"as_many_as_fit_are_not_cut", t_as_many_as_fit_are_not_cut},
            {"the_longest_text", t_the_longest_text},
            {"nothing_gives_nothing", t_nothing_gives_nothing})
