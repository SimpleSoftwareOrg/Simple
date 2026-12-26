#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/marks/marks.h"
#include "lib/view/marks/tests/marks_kit.h"

enum { DEEP = 10, SIDE = 100, MIDDLE = 500, OLD_BYTES = 0xA5 };

static marks_box g_many[MARKS_BOXES_MAX + 1];
static marks_parts g_parts;

static void t_the_innermost_part_is_named(ctest_t *test) {
    marks_kit_row reversed[MARKS_KIT_PAGE];
    for (uint32_t index = 0; index < MARKS_KIT_PAGE; index++) reversed[index] = marks_kit_rows[MARKS_KIT_PAGE - 1 - index];
    CHECK_EQ_STR(test, marks_kit_found(marks_kit_page(), 500, 858), "pay_label pay card page");
    CHECK_EQ_STR(test, marks_kit_found(marks_kit_page(), 100, 858), "pay card page");
    CHECK_EQ_STR(test, marks_kit_found(marks_kit_page(), 500, 780), "card page");
    CHECK_EQ_STR(test, marks_kit_found(marks_kit_page(), 500, 100), "page");
    marks_picture picture = marks_kit_draw(reversed, MARKS_KIT_PAGE, MARKS_KIT_WIDE, MARKS_KIT_HIGH);
    CHECK_EQ_STR(test, marks_kit_found(picture, 500, 858), "pay_label pay card page");
}

static void t_a_place_at_the_edge_belongs_to_the_page(ctest_t *test) {
    CHECK_EQ_STR(test, marks_kit_found(marks_kit_page(), 0, 0), "page");
    CHECK_EQ_STR(test, marks_kit_found(marks_kit_page(), MARKS_WHOLE, MARKS_WHOLE), "foot page");
}

static void t_the_nearest_part_is_beside(ctest_t *test) {
    static const marks_kit_row high = {.name = "high", .left = -10, .top = -40, .width = 100, .height = 50};
    marks_picture inside = marks_kit_draw(&marks_kit_rows[1], 5, MARKS_KIT_WIDE, MARKS_KIT_HIGH);
    CHECK_EQ_STR(test, marks_kit_found(inside, 500, 400), "beside card");
    CHECK_EQ_STR(test, marks_kit_found(inside, 0, 0), "beside card");
    CHECK_EQ_STR(test, marks_kit_found(inside, MARKS_WHOLE, MARKS_WHOLE), "beside card");
    CHECK_EQ_STR(test, marks_kit_found(inside, 500, 940), "beside card");
    marks_picture above = marks_kit_draw(&high, 1, SIDE, SIDE);
    CHECK_EQ_STR(test, marks_kit_found(above, 0, 0), "high");
    CHECK_EQ_STR(test, marks_kit_found(above, 0, SIDE), "beside high");
}

static void check_nothing(ctest_t *test, marks_picture picture) {
    static const marks_parts none;
    const marks_place place = {.across = 0, .down = 0};
    memset(&g_parts, OLD_BYTES, sizeof g_parts);
    CHECK(test, !marks_find(&picture, &place, &g_parts));
    CHECK_EQ_MEM(test, &g_parts, sizeof g_parts, &none, sizeof none);
}

static void t_nothing_drawn_names_nothing(ctest_t *test) {
    static const marks_kit_row thin = {.name = "thin", .height = 10};
    static const marks_kit_row flat = {.name = "flat", .width = 10};
    check_nothing(test, (marks_picture){.width = SIDE, .height = SIDE});
    check_nothing(test, marks_kit_draw(&thin, 1, SIDE, SIDE));
    check_nothing(test, marks_kit_draw(&flat, 1, SIDE, SIDE));
}

static void t_equal_boxes_name_the_later_one_inside(ctest_t *test) {
    static const marks_kit_row outer_first[] = {{.name = "outer", .width = SIDE, .height = SIDE}, {.name = "inner", .width = SIDE, .height = SIDE}};
    static const marks_kit_row inner_first[] = {{.name = "inner", .width = SIDE, .height = SIDE}, {.name = "outer", .width = SIDE, .height = SIDE}};
    CHECK_EQ_STR(test, marks_kit_found(marks_kit_draw(outer_first, 2, SIDE, SIDE), MIDDLE, MIDDLE), "inner outer");
    CHECK_EQ_STR(test, marks_kit_found(marks_kit_draw(inner_first, 2, SIDE, SIDE), MIDDLE, MIDDLE), "outer inner");
}

static void t_two_that_overlap_give_one_chain(ctest_t *test) {
    static const marks_kit_row rows[] = {{.name = "left", .width = 60, .height = SIDE},
                                         {.name = "right", .left = 20, .width = 80, .height = SIDE},
                                         {.name = "dot", .left = 30, .top = 30, .width = 10, .height = 10}};
    CHECK_EQ_STR(test, marks_kit_found(marks_kit_draw(rows, 3, SIDE, SIDE), 350, 350), "dot left");
}

static void t_a_part_that_sticks_out_is_not_inside(ctest_t *test) {
    static const marks_kit_row dot = {.name = "dot", .left = 40, .top = 40, .width = 20, .height = 20};
    static const marks_kit_row around[] = {{.name = "left", .left = 41, .width = 59, .height = SIDE},
                                           {.name = "top", .top = 41, .width = SIDE, .height = 59},
                                           {.name = "right", .width = 59, .height = SIDE},
                                           {.name = "bottom", .width = SIDE, .height = 59}};
    for (uint32_t index = 0; index < 4; index++) {
        const marks_kit_row rows[] = {around[index], dot};
        CHECK_EQ_STR(test, marks_kit_found(marks_kit_draw(rows, 2, SIDE, SIDE), MIDDLE, MIDDLE), "dot");
    }
}

static void t_on_a_tie_the_later_one_is_nearest(ctest_t *test) {
    marks_kit_row rows[] = {{.name = "one", .width = 10, .height = 10}, {.name = "two", .left = 21, .width = 10, .height = 10}};
    CHECK_EQ_STR(test, marks_kit_found(marks_kit_draw(rows, 2, 30, 10), MIDDLE, MIDDLE), "beside two");
    rows[1].left = 22;
    CHECK_EQ_STR(test, marks_kit_found(marks_kit_draw(rows, 2, 30, 10), MIDDLE, MIDDLE), "beside one");
}

static void t_eight_parts_are_kept(ctest_t *test) {
    static const char *const names[DEEP] = {"p0", "p1", "p2", "p3", "p4", "p5", "p6", "p7", "p8", "p9"};
    static marks_kit_row rows[DEEP];
    for (uint32_t index = 0; index < DEEP; index++) {
        rows[index] = (marks_kit_row){.name = names[index], .left = (int32_t)index, .top = (int32_t)index};
        rows[index].width = SIDE - 2 * index;
        rows[index].height = SIDE - 2 * index;
    }
    CHECK_EQ_STR(test, marks_kit_found(marks_kit_draw(rows, DEEP, SIDE, SIDE), MIDDLE, MIDDLE), "p9 p8 p7 p6 p5 p4 p3 p2");
}

static bool is_found(marks_picture picture, uint32_t across, uint32_t down) {
    const marks_place place = {.across = across, .down = down};
    return marks_find(&picture, &place, &g_parts);
}

static marks_picture one_box(int32_t left, int32_t top, uint32_t width, uint32_t height) {
    const marks_kit_row row = {.name = "one", .left = left, .top = top, .width = width, .height = height};
    return marks_kit_draw(&row, 1, SIDE, SIDE);
}

static void t_limits_of_a_picture(ctest_t *test) {
    marks_picture page = marks_kit_page();
    CHECK(test, !is_found(page, MARKS_WHOLE + 1, 0));
    CHECK(test, !is_found(page, 0, MARKS_WHOLE + 1));
    for (uint32_t index = 0; index <= MARKS_BOXES_MAX; index++) g_many[index] = page.boxes[0];
    marks_picture many = {.boxes = g_many, .count = MARKS_BOXES_MAX, .width = SIDE, .height = SIDE};
    CHECK(test, is_found(many, 0, 0));
    many.count++;
    CHECK(test, !is_found(many, 0, 0));
}

static void t_limits_of_the_sides(ctest_t *test) {
    marks_picture page = marks_kit_page();
    page.width = 0;
    CHECK(test, !is_found(page, 0, 0));
    page.width = MARKS_PIXELS_MAX + 1;
    CHECK(test, !is_found(page, 0, 0));
    page.width = MARKS_PIXELS_MAX;
    page.height = MARKS_PIXELS_MAX;
    CHECK(test, is_found(page, MARKS_WHOLE, MARKS_WHOLE));
    page.height = MARKS_PIXELS_MAX + 1;
    CHECK(test, !is_found(page, 0, 0));
    page.height = 0;
    CHECK(test, !is_found(page, 0, 0));
}

static void t_limits_of_a_box(ctest_t *test) {
    const int32_t edge = MARKS_PIXELS_MAX;
    CHECK(test, is_found(one_box(-edge, -edge, MARKS_PIXELS_MAX, MARKS_PIXELS_MAX), MARKS_WHOLE, MARKS_WHOLE));
    CHECK(test, is_found(one_box(edge, edge, MARKS_PIXELS_MAX, MARKS_PIXELS_MAX), 0, 0));
    CHECK(test, !is_found(one_box(-edge - 1, 0, 1, 1), 0, 0));
    CHECK(test, !is_found(one_box(edge + 1, 0, 1, 1), 0, 0));
    CHECK(test, !is_found(one_box(0, -edge - 1, 1, 1), 0, 0));
    CHECK(test, !is_found(one_box(0, edge + 1, 1, 1), 0, 0));
    CHECK(test, !is_found(one_box(0, 0, MARKS_PIXELS_MAX + 1, 1), 0, 0));
    CHECK(test, !is_found(one_box(0, 0, 1, MARKS_PIXELS_MAX + 1), 0, 0));
}

CTEST_SUITE("marks_find", {"the_innermost_part_is_named", t_the_innermost_part_is_named},
            {"a_place_at_the_edge_belongs_to_the_page", t_a_place_at_the_edge_belongs_to_the_page},
            {"the_nearest_part_is_beside", t_the_nearest_part_is_beside},
            {"nothing_drawn_names_nothing", t_nothing_drawn_names_nothing},
            {"equal_boxes_name_the_later_one_inside", t_equal_boxes_name_the_later_one_inside},
            {"two_that_overlap_give_one_chain", t_two_that_overlap_give_one_chain},
            {"a_part_that_sticks_out_is_not_inside", t_a_part_that_sticks_out_is_not_inside},
            {"on_a_tie_the_later_one_is_nearest", t_on_a_tie_the_later_one_is_nearest},
            {"eight_parts_are_kept", t_eight_parts_are_kept},
            {"limits_of_a_picture", t_limits_of_a_picture}, {"limits_of_the_sides", t_limits_of_the_sides},
            {"limits_of_a_box", t_limits_of_a_box})
