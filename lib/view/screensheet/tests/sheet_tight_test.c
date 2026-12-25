#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screensheet/tests/sheet_kit.h"

enum { TIGHT_TEXT = 256 };

typedef struct tight_row {
    const char *instruction;
    uint16_t reason;
    const char *after;
} tight_row;

static void tight_rows_hold(ctest_t *test, sheet_kit_try how, const tight_row *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        how.instruction = rows[index].instruction;
        CHECK_EQ_U64(test, sheet_kit_apply(&how), rows[index].reason);
        CHECK_EQ_STR(test, sheet_kit_text(), rows[index].after);
    }
}

static void t_new_blocks_stay_new_while_the_page_is_over_its_limit(ctest_t *test) {
    static char after[TIGHT_TEXT];
    sheet_kit_try how = {.compiled = "a b c d e", .present = "order a b c x;added x", .instruction = "close a", .most = 4};
    CHECK_EQ_U64(test, sheet_kit_apply(&how), 0);
    CHECK_EQ_STR(test, sheet_kit_text(), "order b c x\nclosed a\nadded x");
    (void)strcpy(after, sheet_kit_text());
    CHECK_EQ_STR(test, sheet_kit_shown(&(sheet_kit_page){"a b c d e", "", after, ""}), "b c d* e* x");
    how.present = after;
    how.instruction = "close b";
    CHECK_EQ_U64(test, sheet_kit_apply(&how), 0);
    CHECK_EQ_STR(test, sheet_kit_text(), "order c d e x\nclosed a b\nadded x");
}

static void t_a_page_over_its_limit_takes_what_makes_ones_own_part_shorter(ctest_t *test) {
    static const tight_row rows[] = {
        {"set a rows standard", 0, "order a b c x\nadded x"},
        {"set a rows 5", 0, "order a b c x\nadded x\nset a rows 5"},
        {"set a rows 15", SCREENREASON_SAME, ""},
        {"set a rows 16", SCREENREASON_FULL, ""},
        {"size a half", SCREENREASON_FULL, ""},
        {"move a bottom b", SCREENREASON_FULL, ""},
        {"add d", SCREENREASON_FULL, ""},
        {"add q", SCREENREASON_FULL, ""},
        {"set . order standard", 0, "added x\nset a rows 15"},
        {"close x", 0, "order a b c\nset a rows 15"},
    };
    sheet_kit_try how = {.compiled = "a b c d e", .present = "order a b c x;added x;set a rows 15", .most = 4};
    tight_rows_hold(test, how, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_sheet_at_its_byte_limit_can_be_made_shorter(ctest_t *test) {
    static const tight_row rows[] = {
        {"set a rows standard", 0, "order c x b a\nadded x\nsize b half"},
        {"set a rows 9", 0, "order c x b a\nadded x\nset a rows 9\nsize b half"},
        {"set a rows 20", 0, "order c x b a\nadded x\nset a rows 20\nsize b half"},
        {"size b standard", 0, "order c x b a\nadded x\nset a rows 19"},
        {"close x", 0, "order c b a\nset a rows 19\nsize b half"},
        {"close b", SCREENREASON_SHEET, ""},
        {"move a top .", 0, "order a c x b\nadded x\nset a rows 19\nsize b half"},
        {"move a top n03", SCREENREASON_SHEET, ""},
        {"set . order standard", 0, "added x\nset a rows 19\nsize b half"},
    };
    static const char present[] = "order c x b a;added x;set a rows 19;size b half";
    sheet_kit_try how = {.compiled = "a b c n00 n01 n02 n03 n04", .present = present, .sheet_max = sizeof present - 1};
    tight_rows_hold(test, how, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_new_block_named_in_the_line_goes_into_the_order(ctest_t *test) {
    static const tight_row rows[] = {
        {"move a top d", 0, "order c a d b\nlater"},
        {"move d top c", 0, "order d c b a\nlater"},
        {"add d", 0, "order c d b a\nlater"},
    };
    sheet_kit_try how = {.compiled = "a b c d e", .present = "order c b a;later", .sheet_max = 19};
    tight_rows_hold(test, how, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_page_of_ones_own_can_be_made_shorter(ctest_t *test) {
    static const tight_row rows[] = {
        {"title Bar", 0, "title Bar\norder c a b\nadded a b c"},
        {"title Thursday", SCREENREASON_FULL, ""},
        {"close a", 0, "title Friday\norder c b\nadded b c"},
        {"size a half", SCREENREASON_FULL, ""},
    };
    sheet_kit_try how = {.is_own_page = true, .present = "title Friday;order c a b;added a b c", .most = 2};
    tight_rows_hold(test, how, rows, sizeof rows / sizeof rows[0]);
}

CTEST_SUITE("screensheet_tight",
    { "new_blocks_stay_new_while_the_page_is_over_its_limit", t_new_blocks_stay_new_while_the_page_is_over_its_limit },
    { "a_page_over_its_limit_takes_what_makes_ones_own_part_shorter", t_a_page_over_its_limit_takes_what_makes_ones_own_part_shorter },
    { "a_sheet_at_its_byte_limit_can_be_made_shorter", t_a_sheet_at_its_byte_limit_can_be_made_shorter },
    { "a_new_block_named_in_the_line_goes_into_the_order", t_a_new_block_named_in_the_line_goes_into_the_order },
    { "a_page_of_ones_own_can_be_made_shorter", t_a_page_of_ones_own_can_be_made_shorter })
