#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screensheet/tests/sheet_kit.h"

typedef struct back_row {
    sheet_kit_try how;
    uint16_t reason;
    const char *after;
} back_row;

static void back_rows_hold(ctest_t *test, const back_row *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_U64(test, sheet_kit_apply(&rows[index].how), rows[index].reason);
        CHECK_EQ_STR(test, sheet_kit_text(), rows[index].after);
    }
}

static void t_settings_of_a_closed_block_can_be_taken_back(ctest_t *test) {
    static const back_row rows[] = {
        {{.compiled = "a b", .present = "closed b;set b rows 9;size b half", .instruction = "set b rows standard"}, 0, "closed b\nsize b half"},
        {{.compiled = "a b", .present = "closed b;set b rows 9;size b half", .instruction = "size b standard"}, 0, "closed b\nset b rows 9"},
        {{.compiled = "a b", .present = "closed b;set b rows 9", .instruction = "set b show standard"}, SCREENREASON_NOT_SHOWN, ""},
        {{.compiled = "a b", .present = "closed b;set b rows 9", .instruction = "size b standard"}, SCREENREASON_NOT_SHOWN, ""},
        {{.compiled = "a b", .present = "closed b;set b rows 9", .instruction = "set b rows 8"}, SCREENREASON_NOT_SHOWN, ""},
        {{.compiled = "a b", .present = "closed a b;set b rows 9", .instruction = "set b rows standard"}, 0, "closed a b"},
    };
    back_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_lines_of_a_block_that_is_gone_can_be_taken_back(ctest_t *test) {
    static const back_row rows[] = {
        {{.compiled = "a", .without = "x", .present = "set x rows 9", .instruction = "set x rows standard"}, 0, ""},
        {{.compiled = "a", .without = "x", .present = "size x half", .instruction = "size x standard"}, 0, ""},
        {{.compiled = "a", .without = "x", .present = "added x", .instruction = "close x"}, 0, ""},
        {{.compiled = "a b", .without = "x", .present = "order b x a;added x", .instruction = "close x"}, 0, "order b a"},
        {{.compiled = "a b", .without = "x", .present = "order b x a", .instruction = "close x"}, 0, "order b a"},
        {{.compiled = "a b", .without = "x", .present = "closed b x", .instruction = "add x"}, 0, "closed b"},
        {{.compiled = "a b", .without = "x", .present = "closed b x", .instruction = "add x top ."}, SCREENREASON_NO_BLOCK, ""},
        {{.compiled = "a b", .without = "x", .present = "", .instruction = "close x"}, SCREENREASON_NOT_SHOWN, ""},
        {{.compiled = "a b", .without = "x", .present = "closed x", .instruction = "close x"}, SCREENREASON_NOT_SHOWN, ""},
        {{.is_own_page = true, .without = "x", .present = "order a x;added a x;size x half", .instruction = "size x standard"}, 0, "order a x\nadded a x"},
        {{.is_own_page = true, .without = "x", .present = "order a x;added a x", .instruction = "close x"}, 0, "order a\nadded a"},
    };
    back_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_closed_block_of_the_standard_comes_back_wherever_it_stands(ctest_t *test) {
    static const back_row rows[] = {
        {{.compiled = "a z", .present = "closed z", .instruction = "add z"}, 0, ""},
        {{.compiled = "a z", .present = "closed z", .instruction = "add z top ."}, 0, "order z a"},
        {{.compiled = "a", .present = "closed z", .instruction = "add z"}, 0, ""},
        {{.compiled = "a", .present = "closed z", .instruction = "add z top ."}, SCREENREASON_PLACE, ""},
    };
    back_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_page_everybody_has_from_an_owner_is_changed_like_any_other(ctest_t *test) {
    static const char club[] = "title Bar;order x a b;added a b x";
    static const back_row rows[] = {
        {{.club = club, .present = "", .instruction = "size a half"}, 0, "size a half"},
        {{.club = club, .present = "", .instruction = "title Mine"}, SCREENREASON_CLUB_TITLE, ""},
        {{.club = club, .present = "", .instruction = "close a"}, 0, "closed a"},
        {{.club = club, .present = "", .instruction = "add q"}, 0, "order x a b q\nadded q"},
        {{.club = club, .present = "order b a", .instruction = "size a half"}, 0, "order x b a\nsize a half"},
        {{.club = club, .present = "order b a", .instruction = "set . order standard"}, 0, ""},
        {{.club = club, .present = "order b a", .instruction = "standard"}, 0, ""},
        {{.is_own_page = true, .present = "order x a b;added a b x", .instruction = "close a"}, 0, "order x b\nadded b x"},
        {{.is_own_page = true, .present = "order x a b;added a b x;set a rows 9", .instruction = "close a"}, 0, "order x b\nadded b x\nset a rows 9"},
    };
    back_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_new_marks_move_along_with_their_blocks(ctest_t *test) {
    CHECK_EQ_STR(test, sheet_kit_shown(&(sheet_kit_page){"x y a q b c", "", "order b a", ""}), "x* y* b c* a q*");
    CHECK_EQ_STR(test, sheet_kit_shown(&(sheet_kit_page){"a x b y", "", "order b a", ""}), "b y* a x*");
}

CTEST_SUITE("screensheet_back",
    { "settings_of_a_closed_block_can_be_taken_back", t_settings_of_a_closed_block_can_be_taken_back },
    { "lines_of_a_block_that_is_gone_can_be_taken_back", t_lines_of_a_block_that_is_gone_can_be_taken_back },
    { "a_closed_block_of_the_standard_comes_back_wherever_it_stands", t_a_closed_block_of_the_standard_comes_back_wherever_it_stands },
    { "a_page_everybody_has_from_an_owner_is_changed_like_any_other", t_a_page_everybody_has_from_an_owner_is_changed_like_any_other },
    { "new_marks_move_along_with_their_blocks", t_new_marks_move_along_with_their_blocks })
