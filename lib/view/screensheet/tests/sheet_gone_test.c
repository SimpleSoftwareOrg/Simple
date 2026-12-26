#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screensheet/tests/sheet_kit.h"

enum { GONE_TEXT = 1024 };

typedef struct gone_row {
    sheet_kit_try how;
    const char *after;
    const char *shown;
} gone_row;

static void gone_rows_hold(ctest_t *test, const gone_row *rows, size_t count) {
    static char after[GONE_TEXT];
    for (size_t index = 0; index < count; index++) {
        const sheet_kit_try *how = &rows[index].how;
        CHECK_EQ_U64(test, sheet_kit_apply(how), 0);
        CHECK_EQ_STR(test, sheet_kit_out(), rows[index].after);
        (void)strcpy(after, sheet_kit_out());
        CHECK_EQ_STR(test, sheet_kit_shown(&(sheet_kit_page){how->compiled, how->is_own_page ? NULL : "", after, ""}), rows[index].shown);
    }
}

static void t_a_block_missing_for_one_release_comes_back_to_its_place(ctest_t *test) {
    static const gone_row rows[] = {
        {{.compiled = "a b c", .without = "x", .present = "order x c b a;added x", .instruction = "size a half"},
         "order x c b a\nadded x\nsize a half", "x c b a"},
        {{.compiled = "a b c", .without = "b", .present = "order c b a", .instruction = "set a rows 5"},
         "order c b a\nset a rows 5", "c b a"},
        {{.compiled = "a b c", .without = "x", .present = "order c x b a;added x", .instruction = "move a top ."},
         "order a c x b\nadded x", "a c x b"},
        {{.compiled = "a b c", .without = "xq", .present = "order c x q b a;added q x", .instruction = "close c"},
         "order x q b a\nclosed c\nadded q x", "x q b a"},
        {{.compiled = "a b c", .without = "x", .present = "order c x a;added x", .instruction = "add d top a"},
         "order c x d a b\nadded d x", "c x d a b"},
    };
    gone_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_block_the_owners_took_away_for_a_while_keeps_its_place(ctest_t *test) {
    CHECK_EQ_U64(test, sheet_kit_apply(&(sheet_kit_try){.compiled = "a c", .present = "order c b a", .instruction = "size a half"}), 0);
    CHECK_EQ_STR(test, sheet_kit_out(), "order c b a\nsize a half");
    CHECK_EQ_U64(test, sheet_kit_apply(&(sheet_kit_try){.compiled = "a c", .present = "order c b a", .instruction = "add b"}), 0);
    CHECK_EQ_STR(test, sheet_kit_out(), "order c a b\nadded b");
}

static void t_a_page_of_ones_own_keeps_the_place_too(ctest_t *test) {
    static const gone_row rows[] = {
        {{.is_own_page = true, .without = "x", .present = "order x a;added a x", .instruction = "title Bar"},
         "title Bar\norder x a\nadded a x", "x a"},
        {{.is_own_page = true, .without = "x", .present = "order b x a;added a b x", .instruction = "close b"},
         "order x a\nadded a x", "x a"},
    };
    gone_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_change_that_changes_nothing_is_still_said_so(ctest_t *test) {
    sheet_kit_try how = {.compiled = "a b", .without = "x", .present = "order x b a;added x", .instruction = "move b top ."};
    CHECK_EQ_U64(test, sheet_kit_apply(&how), SCREENREASON_SAME);
    how.instruction = "add a";
    CHECK_EQ_U64(test, sheet_kit_apply(&how), SCREENREASON_SAME);
}

static void t_a_missing_block_of_the_standard_loses_its_place_for_bytes(ctest_t *test) {
    sheet_kit_try how = {.compiled = "a b c", .without = "b", .present = "order c b a", .instruction = "size a half"};
    how.sheet_max = strlen("order c b a\nsize a half");
    CHECK_EQ_U64(test, sheet_kit_apply(&how), 0);
    CHECK_EQ_STR(test, sheet_kit_out(), "order c b a\nsize a half");
    how.sheet_max--;
    CHECK_EQ_U64(test, sheet_kit_apply(&how), 0);
    CHECK_EQ_STR(test, sheet_kit_out(), "order c a\nsize a half");
    how.sheet_max = strlen("order c a\nsize a half") - 1;
    CHECK_EQ_U64(test, sheet_kit_apply(&how), SCREENREASON_SHEET);
}

static void t_a_missing_block_of_ones_own_never_gives_way_for_bytes(ctest_t *test) {
    sheet_kit_try how = {.compiled = "a b c", .without = "xb", .present = "order x c b a;added x", .instruction = "size a half"};
    how.sheet_max = strlen("order x c b a\nadded x\nsize a half") - 1;
    CHECK_EQ_U64(test, sheet_kit_apply(&how), 0);
    CHECK_EQ_STR(test, sheet_kit_out(), "order x c a\nadded x\nsize a half");
    how.sheet_max = strlen("order x c a\nadded x\nsize a half") - 1;
    CHECK_EQ_U64(test, sheet_kit_apply(&how), SCREENREASON_SHEET);
    CHECK_EQ_STR(test, sheet_kit_out(), "");
    CHECK_EQ_STR(test, sheet_kit_sentence(), "This arrangement is too long to keep. Close a block first.");
    how = (sheet_kit_try){.is_own_page = true, .without = "x", .present = "order x a;added a x", .instruction = "size a half", .sheet_max = 30};
    CHECK_EQ_U64(test, sheet_kit_apply(&how), SCREENREASON_SHEET);
    how.sheet_max = 31;
    CHECK_EQ_U64(test, sheet_kit_apply(&how), 0);
}

static void t_an_order_of_40_names_has_no_room_for_a_missing_one(ctest_t *test) {
    static const char compiled[] = "n00 n01 n02 n03 n04 n05 n06 n07 n08 n09 n10 n11 n12 n13 n14 n15 n16 n17 n18 n19 "
                                   "n20 n21 n22 n23 n24 n25 n26 n27 n28 n29 n30 n31 n32 n33 n34 n35 n36 n37 n38";
    static char present[GONE_TEXT];
    (void)strcpy(present, "order x ");
    (void)strcat(present, compiled);
    (void)strcat(present, ";added x");
    sheet_kit_try how = {.compiled = compiled, .without = "x", .present = present, .instruction = "size n00 half", .most = 40};
    CHECK_EQ_U64(test, sheet_kit_apply(&how), 0);
    CHECK_EQ_U64(test, sheet_kit_room()->sheet.order_count, 40);
    how.instruction = "add a";
    CHECK_EQ_U64(test, sheet_kit_apply(&how), 0);
    CHECK_EQ_U64(test, sheet_kit_room()->sheet.order_count, 40);
    CHECK_EQ_U64(test, strncmp(sheet_kit_out(), "order n00 ", 10), 0);
    CHECK(test, strstr(sheet_kit_out(), "n38 a\nadded a x") != NULL);
}

CTEST_SUITE("screensheet_gone",
    { "a_block_missing_for_one_release_comes_back_to_its_place", t_a_block_missing_for_one_release_comes_back_to_its_place },
    { "a_block_the_owners_took_away_for_a_while_keeps_its_place", t_a_block_the_owners_took_away_for_a_while_keeps_its_place },
    { "a_page_of_ones_own_keeps_the_place_too", t_a_page_of_ones_own_keeps_the_place_too },
    { "a_change_that_changes_nothing_is_still_said_so", t_a_change_that_changes_nothing_is_still_said_so },
    { "a_missing_block_of_the_standard_loses_its_place_for_bytes", t_a_missing_block_of_the_standard_loses_its_place_for_bytes },
    { "a_missing_block_of_ones_own_never_gives_way_for_bytes", t_a_missing_block_of_ones_own_never_gives_way_for_bytes },
    { "an_order_of_40_names_has_no_room_for_a_missing_one", t_an_order_of_40_names_has_no_room_for_a_missing_one })
