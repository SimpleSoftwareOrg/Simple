#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screensheet/tests/sheet_kit.h"

typedef struct place_row {
    const char *present;
    const char *instruction;
    const char *after;
} place_row;

static uint16_t place_reason(const char *present, const char *instruction) {
    return sheet_kit_apply(&(sheet_kit_try){.compiled = "a b c d", .present = present, .instruction = instruction});
}

static void place_rows_hold(ctest_t *test, const place_row *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_U64(test, place_reason(rows[index].present, rows[index].instruction), 0);
        CHECK_EQ_STR(test, sheet_kit_text(), rows[index].after);
    }
}

static void t_move_writes_the_whole_order(ctest_t *test) {
    static const place_row rows[] = {
        {"", "move c top .", "order c a b d"},
        {"", "move a bottom .", "order b c d a"},
        {"", "move d top b", "order a d b c"},
        {"", "move a bottom c", "order b c a d"},
        {"", "move a top .", "order a b c d"},
        {"order d c b a", "move a top c", "order d a c b"},
        {"closed b;added x", "move x top c", "order a x c d\nclosed b\nadded x"},
    };
    place_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_add_brings_a_block_of_the_standard_to_its_place(ctest_t *test) {
    static const place_row rows[] = {
        {"closed b", "add b", ""},
        {"closed a b", "add b", "closed a"},
        {"order d c a;closed b", "add b", "order d c a b"},
        {"order d c b;closed a", "add a", "order a d c b"},
        {"closed b", "add b top .", "order b a c d"},
        {"closed b", "add b bottom d", "order a c d b"},
    };
    place_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_add_puts_another_block_at_the_end_and_marks_it(ctest_t *test) {
    static const place_row rows[] = {
        {"", "add x", "order a b c d x\nadded x"},
        {"", "add a_2", "order a b c d a_2\nadded a_2"},
        {"", "add x top c", "order a b x c d\nadded x"},
        {"closed x", "add x", "order a b c d x\nadded x"},
        {"order a b c d x;added x", "add q bottom a", "order a q b c d x\nadded q x"},
    };
    place_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_add_of_a_shown_block_keeps_it_at_its_place(ctest_t *test) {
    static const place_row rows[] = {{"order d b a", "add c", "order d b c a"}, {"", "add a", "order a b c d"}};
    place_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
    CHECK_EQ_U64(test, place_reason("", "add a top ."), SCREENREASON_ALREADY);
}

static void t_close_takes_a_block_away_and_keeps_its_settings(ctest_t *test) {
    static const place_row rows[] = {
        {"", "close b", "closed b"},
        {"order d c b a", "close b", "order d c a\nclosed b"},
        {"order a b c d x;added x;set x rows 5", "close x", "order a b c d\nset x rows 5"},
        {"order b c d a;added a", "close a", "order b c d\nclosed a"},
        {"closed d;set b rows 5;size b half", "close b", "closed b d\nset b rows 5\nsize b half"},
    };
    place_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_any_change_takes_new_blocks_into_an_order(ctest_t *test) {
    static const place_row rows[] = {
        {"order d b a", "set a rows 5", "order d b c a\nset a rows 5"},
        {"order d b a", "size a half", "order d b c a\nsize a half"},
        {"order d b a;closed c", "set a rows 5", "order d b a\nclosed c\nset a rows 5"},
        {"order d b a;added x", "set . order standard", "added x"},
    };
    place_rows_hold(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_place_that_is_not_there_is_refused(ctest_t *test) {
    CHECK_EQ_U64(test, place_reason("", "move x top ."), SCREENREASON_NOT_SHOWN);
    CHECK_EQ_U64(test, place_reason("closed b", "move b top ."), SCREENREASON_NOT_SHOWN);
    CHECK_EQ_U64(test, place_reason("", "close x"), SCREENREASON_NOT_SHOWN);
    CHECK_EQ_U64(test, place_reason("", "set x rows 5"), SCREENREASON_NOT_SHOWN);
    CHECK_EQ_U64(test, place_reason("", "size x half"), SCREENREASON_NOT_SHOWN);
    CHECK_EQ_U64(test, place_reason("", "move a top x"), SCREENREASON_TARGET);
    CHECK_EQ_U64(test, place_reason("", "add x top q"), SCREENREASON_TARGET);
    CHECK_EQ_U64(test, place_reason("", "add nothing"), SCREENREASON_NO_BLOCK);
    CHECK_EQ_U64(test, place_reason("", "add z"), SCREENREASON_PLACE);
    CHECK_EQ_U64(test, place_reason("", "move a top a"), SCREENREASON_SAME);
    CHECK_EQ_STR(test, sheet_kit_text(), "");
}

static void t_a_page_of_ones_own_holds_what_was_added(ctest_t *test) {
    sheet_kit_try own = {.is_own_page = true, .present = "title Friday", .instruction = "add z"};
    CHECK_EQ_U64(test, sheet_kit_apply(&own), SCREENREASON_PLACE);
    own.instruction = "add c";
    CHECK_EQ_U64(test, sheet_kit_apply(&own), 0);
    CHECK_EQ_STR(test, sheet_kit_text(), "title Friday\norder c\nadded c");
    own = (sheet_kit_try){.is_own_page = true, .present = "order c a", .instruction = "title Bar"};
    CHECK_EQ_U64(test, sheet_kit_apply(&own), 0);
    CHECK_EQ_STR(test, sheet_kit_text(), "title Bar\norder c a\nadded a c");
    own.present = "added a c";
    CHECK_EQ_U64(test, sheet_kit_apply(&own), 0);
    CHECK_EQ_STR(test, sheet_kit_text(), "title Bar\norder a c\nadded a c");
    own.instruction = "set . order standard";
    CHECK_EQ_U64(test, sheet_kit_apply(&own), SCREENREASON_SAME);
    own.instruction = "standard";
    CHECK_EQ_U64(test, sheet_kit_apply(&own), SCREENREASON_EMPTY);
}

static void t_the_last_block_stays(ctest_t *test) {
    CHECK_EQ_U64(test, place_reason("closed b c d", "close a"), SCREENREASON_EMPTY);
    CHECK_EQ_U64(test, place_reason("order a;closed b c d", "close a"), SCREENREASON_EMPTY);
    CHECK_EQ_U64(test, place_reason("closed c d", "close a"), 0);
}

CTEST_SUITE("screensheet_place",
    { "move_writes_the_whole_order", t_move_writes_the_whole_order },
    { "add_brings_a_block_of_the_standard_to_its_place", t_add_brings_a_block_of_the_standard_to_its_place },
    { "add_puts_another_block_at_the_end_and_marks_it", t_add_puts_another_block_at_the_end_and_marks_it },
    { "add_of_a_shown_block_keeps_it_at_its_place", t_add_of_a_shown_block_keeps_it_at_its_place },
    { "close_takes_a_block_away_and_keeps_its_settings", t_close_takes_a_block_away_and_keeps_its_settings },
    { "any_change_takes_new_blocks_into_an_order", t_any_change_takes_new_blocks_into_an_order },
    { "a_place_that_is_not_there_is_refused", t_a_place_that_is_not_there_is_refused },
    { "a_page_of_ones_own_holds_what_was_added", t_a_page_of_ones_own_holds_what_was_added },
    { "the_last_block_stays", t_the_last_block_stays })
