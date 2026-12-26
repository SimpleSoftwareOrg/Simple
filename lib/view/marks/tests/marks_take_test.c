#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/view/marks/marks.h"
#include "lib/view/marks/tests/marks_kit.h"

enum { LONG_TEXT = MARKS_TEXT_MAX + 1 };

static marks_list g_list;
static marks_list g_other;
static marks_parts g_parts;

static core_str_t letters(size_t count) {
    static char text[LONG_TEXT];
    memset(text, 'x', sizeof text);
    return (core_str_t){.ptr = text, .len = count};
}

static marks_press start(void) {
    memset(&g_list, 0, sizeof g_list);
    memset(&g_parts, 0, sizeof g_parts);
    g_parts.count = 1;
    g_parts.rows[0] = marks_kit_part("pay", "Button", "Pay now");
    return marks_kit_press();
}

static void t_a_press_becomes_a_mark(ctest_t *test) {
    marks_press press = start();
    const marks_mark *mark = &g_list.marks[1];
    CHECK_EQ_U64(test, marks_take(&g_list, &press), MARKS_TAKEN);
    CHECK_EQ_U64(test, marks_take(&g_list, &press), MARKS_TAKEN);
    CHECK_EQ_U64(test, g_list.count, 2);
    CHECK_EQ_U64(test, g_list.marks[0].number, 1);
    CHECK_EQ_U64(test, mark->number, 2);
    CHECK(test, core_str_eq(mark->screen, press.screen));
    CHECK(test, core_str_eq(mark->text, press.text));
    CHECK_EQ_U64(test, mark->place.across, 404);
    CHECK_EQ_U64(test, mark->place.down, 825);
    CHECK_EQ_U64(test, mark->width, 390);
    CHECK_EQ_U64(test, mark->variant, 1);
    CHECK_EQ_U64(test, mark->parts.count, 1);
    CHECK(test, !mark->parts.beside);
    CHECK(test, core_str_eq(mark->parts.rows[0].name, core_str_from_cstr("pay")));
    CHECK(test, core_str_eq(mark->parts.rows[0].kind, core_str_from_cstr("Button")));
    CHECK(test, core_str_eq(mark->parts.rows[0].label, core_str_from_cstr("Pay now")));
}

static void t_live_and_picture_give_the_same_line(ctest_t *test) {
    static const char line[] = "1. checkout / pay (Button \"Pay now\"), 390 px wide, 10 across 85 down: the person wrote \"too small\"";
    marks_press press = start();
    marks_picture picture = marks_kit_page();
    press.place = (marks_place){.across = 100, .down = 858};
    press.parts = &g_parts;
    g_parts.count = 3;
    g_parts.rows[1] = marks_kit_part("card", "Card", NULL);
    g_parts.rows[2] = marks_kit_part("page", "Column", NULL);
    CHECK_EQ_U64(test, marks_take(&g_list, &press), MARKS_TAKEN);
    memset(&g_other, 0, sizeof g_other);
    CHECK(test, marks_find(&picture, &press.place, &g_parts));
    CHECK_EQ_U64(test, marks_take(&g_other, &press), MARKS_TAKEN);
    CHECK_EQ_STR(test, marks_kit_names(&g_list.marks[0].parts), "pay card page");
    CHECK_EQ_STR(test, marks_kit_names(&g_other.marks[0].parts), "pay card page");
    CHECK_EQ_STR(test, marks_kit_line(&g_list.marks[0]), line);
    CHECK_EQ_STR(test, marks_kit_line(&g_other.marks[0]), line);
}

static void t_a_part_beside_stays_beside(ctest_t *test) {
    marks_press press = start();
    g_parts.beside = true;
    press.parts = &g_parts;
    CHECK_EQ_U64(test, marks_take(&g_list, &press), MARKS_TAKEN);
    CHECK_EQ_STR(test, marks_kit_names(&g_list.marks[0].parts), "beside pay");
}

static void t_the_33rd_mark_is_refused(ctest_t *test) {
    marks_press press = start();
    for (uint32_t index = 0; index < MARKS_MAX; index++) {
        CHECK_EQ_U64(test, marks_take(&g_list, &press), MARKS_TAKEN);
        CHECK_EQ_U64(test, g_list.marks[index].number, index + 1);
    }
    memcpy(&g_other, &g_list, sizeof g_other);
    CHECK_EQ_U64(test, marks_take(&g_list, &press), MARKS_FULL);
    CHECK_EQ_MEM(test, &g_list, sizeof g_list, &g_other, sizeof g_other);
}

static void t_the_last_number_is_not_passed(ctest_t *test) {
    marks_press press = start();
    CHECK_EQ_U64(test, marks_take(&g_list, &press), MARKS_TAKEN);
    g_list.marks[0].number = UINT32_MAX - 1;
    CHECK_EQ_U64(test, marks_take(&g_list, &press), MARKS_TAKEN);
    CHECK_EQ_U64(test, g_list.marks[1].number, UINT32_MAX);
    CHECK_EQ_U64(test, marks_take(&g_list, &press), MARKS_FULL);
    CHECK_EQ_U64(test, g_list.count, 2);
}

static void t_another_page_is_refused(ctest_t *test) {
    marks_press press = start();
    CHECK_EQ_U64(test, marks_take(&g_list, &press), MARKS_TAKEN);
    press.variant = 2;
    CHECK_EQ_U64(test, marks_take(&g_list, &press), MARKS_OTHER_PAGE);
    press.variant = 1;
    press.screen = core_str_from_cstr("cart");
    CHECK_EQ_U64(test, marks_take(&g_list, &press), MARKS_OTHER_PAGE);
    CHECK_EQ_U64(test, g_list.count, 1);
}

static void check_answer(ctest_t *test, marks_press press, marks_rc answer) {
    memset(&g_list, 0, sizeof g_list);
    CHECK_EQ_U64(test, marks_take(&g_list, &press), answer);
    CHECK_EQ_U64(test, g_list.count, answer == MARKS_TAKEN ? 1 : 0);
}

static void check_screen(ctest_t *test, core_str_t screen, marks_rc answer) {
    marks_press press = start();
    press.screen = screen;
    check_answer(test, press, answer);
}

static void check_part(ctest_t *test, core_str_t name, core_str_t kind, marks_rc answer) {
    marks_press press = start();
    g_parts.count = 2;
    g_parts.rows[1] = (marks_part){.name = name, .kind = kind};
    press.parts = &g_parts;
    check_answer(test, press, answer);
}

static void check_count(ctest_t *test, uint32_t count, marks_rc answer) {
    marks_press press = start();
    for (uint32_t index = 0; index < MARKS_PARTS_MAX; index++) g_parts.rows[index] = g_parts.rows[0];
    g_parts.count = count;
    press.parts = &g_parts;
    check_answer(test, press, answer);
}

static void check_text(ctest_t *test, core_str_t text, marks_rc answer) {
    marks_press press = start();
    press.text = text;
    check_answer(test, press, answer);
}

static void check_size(ctest_t *test, uint32_t variant, uint32_t width, marks_rc answer) {
    marks_press press = start();
    press.variant = variant;
    press.width = width;
    check_answer(test, press, answer);
}

static void check_place(ctest_t *test, uint32_t across, uint32_t down, marks_rc answer) {
    marks_press press = start();
    press.place = (marks_place){.across = across, .down = down};
    check_answer(test, press, answer);
}

static void t_each_bad_press_has_its_reason(ctest_t *test) {
    const core_str_t pay = core_str_from_cstr("pay");
    check_size(test, 0, 390, MARKS_BAD_PAGE);
    check_size(test, MARKS_VARIANTS_MAX + 1, 390, MARKS_BAD_PAGE);
    check_screen(test, core_str_from_cstr(""), MARKS_BAD_PAGE);
    check_screen(test, letters(MARKS_NAME_MAX + 1), MARKS_BAD_PAGE);
    check_screen(test, core_str_from_cstr("a b"), MARKS_BAD_PAGE);
    check_screen(test, core_str_from_cstr("a\"b"), MARKS_BAD_PAGE);
    check_size(test, 1, 0, MARKS_BAD_WIDTH);
    check_size(test, 1, MARKS_PIXELS_MAX + 1, MARKS_BAD_WIDTH);
    check_place(test, MARKS_WHOLE + 1, 0, MARKS_BAD_PLACE);
    check_place(test, 0, MARKS_WHOLE + 1, MARKS_BAD_PLACE);
    check_part(test, core_str_from_cstr(""), pay, MARKS_BAD_PART);
    check_part(test, letters(MARKS_NAME_MAX + 1), pay, MARKS_BAD_PART);
    check_part(test, core_str_from_cstr("a\nb"), pay, MARKS_BAD_PART);
    check_part(test, pay, core_str_from_cstr("a b"), MARKS_BAD_PART);
    check_text(test, core_str_from_cstr(""), MARKS_BAD_TEXT);
    check_text(test, core_str_from_cstr(" \n"), MARKS_BAD_TEXT);
    check_text(test, letters(MARKS_TEXT_MAX + 1), MARKS_BAD_TEXT);
    check_count(test, MARKS_PARTS_MAX + 1, MARKS_BAD_PART);
}

static void t_a_name_has_only_signs_that_show(ctest_t *test) {
    check_screen(test, core_str_from_cstr("!~"), MARKS_TAKEN);
    check_screen(test, core_str_from_cstr("a\\b"), MARKS_BAD_PAGE);
    check_screen(test, core_str_from_cstr("a\x7F"), MARKS_BAD_PAGE);
    check_screen(test, core_str_from_cstr("\xC3\xA9"), MARKS_BAD_PAGE);
}

static void t_each_edge_is_taken(ctest_t *test) {
    marks_press press = start();
    press.parts = NULL;
    check_answer(test, press, MARKS_TAKEN);
    check_size(test, MARKS_VARIANTS_MAX, 1, MARKS_TAKEN);
    check_size(test, 1, MARKS_PIXELS_MAX, MARKS_TAKEN);
    check_place(test, 0, 0, MARKS_TAKEN);
    check_place(test, MARKS_WHOLE, MARKS_WHOLE, MARKS_TAKEN);
    check_screen(test, letters(MARKS_NAME_MAX), MARKS_TAKEN);
    check_part(test, letters(MARKS_NAME_MAX), letters(MARKS_NAME_MAX), MARKS_TAKEN);
    check_part(test, letters(1), core_str_from_cstr(""), MARKS_TAKEN);
    check_text(test, letters(MARKS_TEXT_MAX), MARKS_TAKEN);
    check_count(test, MARKS_PARTS_MAX, MARKS_TAKEN);
    CHECK_EQ_STR(test, marks_kit_names(&g_list.marks[0].parts), "pay pay pay pay pay pay pay pay");
}

CTEST_SUITE("marks_take", {"a_press_becomes_a_mark", t_a_press_becomes_a_mark},
            {"live_and_picture_give_the_same_line", t_live_and_picture_give_the_same_line},
            {"a_part_beside_stays_beside", t_a_part_beside_stays_beside}, {"the_33rd_mark_is_refused", t_the_33rd_mark_is_refused},
            {"the_last_number_is_not_passed", t_the_last_number_is_not_passed},
            {"another_page_is_refused", t_another_page_is_refused},
            {"each_bad_press_has_its_reason", t_each_bad_press_has_its_reason},
            {"a_name_has_only_signs_that_show", t_a_name_has_only_signs_that_show}, {"each_edge_is_taken", t_each_edge_is_taken})
