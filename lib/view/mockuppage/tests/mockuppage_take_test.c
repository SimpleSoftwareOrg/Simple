#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/mockuppage/tests/mockuppage_kit.h"

static mockuppage_state take_before;

static void take_start(ctest_t *test, uint32_t variants, bool marking) {
    CHECK(test, mockuppage_kit_round(variants));
    if (marking) CHECK_EQ_I64(test, mockuppage_kit_look("mark"), MOCKUPPAGE_LOOKED);
}

static void take_keep(ctest_t *test, const char *part, const char *text) {
    CHECK_EQ_I64(test, mockuppage_kit_place(part, 500, 800), MOCKUPPAGE_PLACED);
    CHECK_EQ_I64(test, mockuppage_kit_keep(text), MOCKUPPAGE_KEPT);
}

static void t_marking_does_not_tap_through(ctest_t *test) {
    const mockuppage_state *state = &mockuppage_kit_now()->state;
    take_start(test, 2, true);
    CHECK_EQ_I64(test, mockuppage_kit_tap("m1_pay"), MOCKUPPAGE_NOTHING);
    CHECK_EQ_U64(test, state->screen, 0);
    CHECK_EQ_I64(test, mockuppage_kit_look("mark"), MOCKUPPAGE_LOOKED);
    CHECK_EQ_I64(test, mockuppage_kit_place("m1_pay", 500, 800), MOCKUPPAGE_NOTHING);
    CHECK_EQ_I64(test, mockuppage_kit_tap("m1_pay"), MOCKUPPAGE_MOVED);
    CHECK_EQ_U64(test, state->screen, 1);
}

static void t_a_mark_names_the_part_of_the_right_proposal(ctest_t *test) {
    static marks_list list;
    mockuppage_kit *kit = mockuppage_kit_now();
    static marks_parts parts;
    static marks_press press;
    take_start(test, 2, true);
    take_keep(test, "m2_pay", "Too small");
    CHECK_EQ_U64(test, kit->state.rows[0].spot.variant, 2);
    CHECK_EQ_STR(test, kit->state.rows[0].spot.part, "pay");
    CHECK(test, mockuppage_marked(&kit->eyes, &kit->state.rows[0], &parts, &press));
    memset(&list, 0, sizeof list);
    CHECK_EQ_I64(test, marks_take(&list, &press), MARKS_TAKEN);
    CHECK_EQ_U64(test, list.marks[0].variant, 2);
    CHECK_EQ_U64(test, list.marks[0].width, 640);
    CHECK_EQ_U64(test, list.marks[0].parts.count, 2);
    CHECK(test, core_str_eq(list.marks[0].parts.rows[0].name, core_str_from_cstr("pay")));
    CHECK(test, core_str_eq(list.marks[0].parts.rows[0].label, core_str_from_cstr("Pay now")));
    CHECK(test, core_str_eq(list.marks[0].parts.rows[1].name, core_str_from_cstr("root")));
}

static void t_a_place_beside_every_part_has_no_part(ctest_t *test) {
    mockuppage_kit *kit = mockuppage_kit_now();
    static marks_parts parts;
    static marks_press press;
    take_start(test, 2, true);
    take_keep(test, "LookLayer1", "Empty here");
    CHECK_EQ_STR(test, kit->state.rows[0].spot.part, "");
    CHECK_EQ_U64(test, kit->state.rows[0].spot.variant, 1);
    CHECK(test, mockuppage_marked(&kit->eyes, &kit->state.rows[0], &parts, &press));
    CHECK(test, press.parts == NULL);
    take_keep(test, "m2Line", "Why this line?");
    CHECK_EQ_U64(test, kit->state.rows[1].spot.variant, 2);
}

static void t_a_place_that_is_not_shown_is_nothing(ctest_t *test) {
    static const char *const parts[] = {"m2_pay", "m3_pay", "m1_gone", "m1_note", "LookLayer2", "LookMark", "", "pay"};
    take_start(test, 2, true);
    CHECK_EQ_I64(test, mockuppage_kit_look("only 1"), MOCKUPPAGE_LOOKED);
    take_before = mockuppage_kit_now()->state;
    for (size_t index = 0; index < sizeof parts / sizeof *parts; index++) {
        CHECK_EQ_I64(test, mockuppage_kit_place(parts[index], 1, 1), MOCKUPPAGE_NOTHING);
        CHECK_EQ_I64(test, memcmp(&take_before, &mockuppage_kit_now()->state, sizeof take_before), 0);
    }
}

static void t_the_frame_keeps_the_marks(ctest_t *test) {
    take_start(test, 1, true);
    CHECK_EQ_I64(test, mockuppage_kit_look("width 390"), MOCKUPPAGE_LOOKED);
    take_keep(test, "m1_pay", "Too small");
    CHECK_EQ_U64(test, mockuppage_kit_now()->state.rows[0].spot.width, 390);
    CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/marks1"), "[{\"x\":500,\"y\":800,\"number\":1,\"tone\":\"accent\"}]");
    CHECK_EQ_I64(test, mockuppage_kit_look("width 1440"), MOCKUPPAGE_LOOKED);
    CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/width"), "1440");
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/marks1"), "[{\"x\":500,\"y\":800,\"number\":1,\"tone\":\"quiet\"}]");
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/remarks"), "[{\"words\":\"1. Proposal A, cart, pay: Too small\",\"acts\":[{\"number\":1}]}]");
    CHECK_EQ_I64(test, strncmp(mockuppage_kit_sent(), "{\"version\":\"1.0\",\"updateDataModel\"", 34), 0);
}

static void t_a_size_is_for_one_proposal(ctest_t *test) {
    static const char *const views[] = {"width 391", "width", "width 0390", "only 0", "only 3", "only 12", "pair 2", "pair 0", "Mark", "mark 1", ""};
    take_start(test, 2, false);
    CHECK_EQ_I64(test, mockuppage_kit_look("width 390"), MOCKUPPAGE_REFUSED);
    CHECK_EQ_I64(test, mockuppage_kit_look("only 2"), MOCKUPPAGE_LOOKED);
    CHECK_EQ_I64(test, mockuppage_kit_look("width 820"), MOCKUPPAGE_LOOKED);
    take_before = mockuppage_kit_now()->state;
    for (size_t index = 0; index < sizeof views / sizeof *views; index++) CHECK_EQ_I64(test, mockuppage_kit_look(views[index]), MOCKUPPAGE_REFUSED);
    CHECK_EQ_I64(test, memcmp(&take_before, &mockuppage_kit_now()->state, sizeof take_before), 0);
    CHECK_EQ_I64(test, mockuppage_kit_look("pair 1"), MOCKUPPAGE_LOOKED);
    CHECK_EQ_U64(test, mockuppage_kit_now()->state.width, 0);
}

static void t_a_walk_moves_both_and_goes_back(ctest_t *test) {
    const mockuppage_state *state = &mockuppage_kit_now()->state;
    take_start(test, 2, false);
    CHECK_EQ_I64(test, mockuppage_kit_tap("m2_pay"), MOCKUPPAGE_MOVED);
    CHECK_EQ_I64(test, mockuppage_kit_tap("m1_done"), MOCKUPPAGE_MOVED);
    CHECK_EQ_U64(test, state->screen, 2);
    CHECK_EQ_I64(test, mockuppage_kit_tap("m1_words"), MOCKUPPAGE_STAYED);
    CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/notes"), "[{\"words\":\"This part leads nowhere yet.\"}]");
    CHECK_EQ_I64(test, mockuppage_kit_look("start"), MOCKUPPAGE_MOVED);
    CHECK_EQ_U64(test, state->screen, 0);
    CHECK_EQ_I64(test, state->note, MOCKUPPAGE_QUIET);
}

static void t_a_number_is_never_used_again(ctest_t *test) {
    const mockuppage_state *state = &mockuppage_kit_now()->state;
    take_start(test, 2, true);
    take_keep(test, "m1_pay", "a");
    take_keep(test, "m2_pay", "b");
    CHECK_EQ_I64(test, mockuppage_kit_take(MOCKUPPAGE_PRESS_DROP, 1), MOCKUPPAGE_DROPPED);
    CHECK_EQ_I64(test, mockuppage_kit_take(MOCKUPPAGE_PRESS_DROP, 1), MOCKUPPAGE_NOTHING);
    CHECK_EQ_U64(test, state->count, 1);
    CHECK_EQ_STR(test, state->rows[0].text, "b");
    take_keep(test, "m1_title", "c");
    CHECK_EQ_U64(test, state->rows[1].number, 3);
    CHECK_EQ_U64(test, state->next, 4);
    CHECK_EQ_U64(test, mockuppage_kit_now()->bar.remarks, 2);
}

static void t_a_remark_needs_words(ctest_t *test) {
    static char text[MOCKUPPAGE_TEXT_MAX + 2];
    memset(text, 'a', MOCKUPPAGE_TEXT_MAX + 1);
    take_start(test, 2, true);
    CHECK_EQ_I64(test, mockuppage_kit_keep("early"), MOCKUPPAGE_NOTHING);
    CHECK_EQ_I64(test, mockuppage_kit_place("m1_pay", 0, 1000), MOCKUPPAGE_PLACED);
    CHECK_EQ_I64(test, mockuppage_kit_keep(" \n "), MOCKUPPAGE_REFUSED);
    CHECK_EQ_I64(test, mockuppage_kit_keep(text), MOCKUPPAGE_REFUSED);
    CHECK(test, mockuppage_kit_now()->state.writing);
    text[MOCKUPPAGE_TEXT_MAX] = '\0';
    CHECK_EQ_I64(test, mockuppage_kit_keep(text), MOCKUPPAGE_KEPT);
    CHECK_EQ_I64(test, mockuppage_kit_keep(text), MOCKUPPAGE_NOTHING);
    CHECK_EQ_I64(test, mockuppage_kit_place("m1_pay", 1, 1), MOCKUPPAGE_PLACED);
    CHECK_EQ_I64(test, mockuppage_kit_take(MOCKUPPAGE_PRESS_LEAVE, 0), MOCKUPPAGE_LEFT);
    CHECK_EQ_I64(test, mockuppage_kit_take(MOCKUPPAGE_PRESS_LEAVE, 0), MOCKUPPAGE_NOTHING);
}

static void t_forty_remarks_are_the_most(ctest_t *test) {
    take_start(test, 2, true);
    for (uint32_t index = 0; index < MOCKUPPAGE_REMARKS_MAX; index++) take_keep(test, "m2_pay", "a");
    CHECK_EQ_I64(test, mockuppage_kit_place("m2_pay", 1, 1), MOCKUPPAGE_REFUSED);
    CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_OK);
    CHECK(test, strstr(mockuppage_kit_data("/look/notes"), "There are 40 remarks, and that is the most.") != NULL);
}

static void t_remark_numbers_stop_before_max(ctest_t *test) {
    mockuppage_kit *kit = mockuppage_kit_now();
    static mockuppage_row rows[2];
    rows[0] = (mockuppage_row){.text = core_str_from_cstr("old"), .part = core_str_from_cstr("pay"), .screen = core_str_from_cstr("cart"),
                               .place = {1, 1}, .number = 1, .variant = 1, .width = 640, .fate = MOCKUPPAGE_OPEN};
    rows[1] = (mockuppage_row){.text = core_str_from_cstr("edge"), .part = core_str_from_cstr("pay"), .screen = core_str_from_cstr("cart"),
                               .place = {1, 1}, .number = UINT32_MAX - 2, .variant = 1, .width = 640, .fate = MOCKUPPAGE_OPEN};
    CHECK(test, mockuppage_kit_round(2));
    kit->opening.rows = rows;
    kit->opening.row_count = 2;
    CHECK(test, mockuppage_begin(&kit->state, &kit->opening));
    CHECK_EQ_I64(test, mockuppage_kit_look("mark"), MOCKUPPAGE_LOOKED);
    take_keep(test, "m1_pay", "last");
    CHECK_EQ_U64(test, kit->state.rows[2].number, UINT32_MAX - 1);
    CHECK_EQ_U64(test, kit->state.next, UINT32_MAX);
    CHECK_EQ_I64(test, mockuppage_kit_place("m1_pay", 1, 1), MOCKUPPAGE_REFUSED);
    CHECK(test, !kit->state.writing);
    CHECK_EQ_I64(test, kit->state.note, MOCKUPPAGE_QUIET);
    CHECK_EQ_I64(test, mockuppage_kit_keep("after"), MOCKUPPAGE_NOTHING);
    kit->state.writing = true;
    CHECK_EQ_I64(test, mockuppage_kit_keep("forced"), MOCKUPPAGE_NOTHING);
    CHECK_EQ_U64(test, kit->state.count, 3);
    CHECK_EQ_U64(test, kit->state.next, UINT32_MAX);
}

CTEST_SUITE("mockuppage_take",
            {"marking_does_not_tap_through", t_marking_does_not_tap_through},
            {"a_mark_names_the_part_of_the_right_proposal", t_a_mark_names_the_part_of_the_right_proposal},
            {"a_place_beside_every_part_has_no_part", t_a_place_beside_every_part_has_no_part},
            {"a_place_that_is_not_shown_is_nothing", t_a_place_that_is_not_shown_is_nothing},
            {"the_frame_keeps_the_marks", t_the_frame_keeps_the_marks},
            {"a_size_is_for_one_proposal", t_a_size_is_for_one_proposal},
            {"a_walk_moves_both_and_goes_back", t_a_walk_moves_both_and_goes_back},
            {"a_number_is_never_used_again", t_a_number_is_never_used_again},
            {"a_remark_needs_words", t_a_remark_needs_words},
            {"forty_remarks_are_the_most", t_forty_remarks_are_the_most},
            {"remark_numbers_stop_before_max", t_remark_numbers_stop_before_max})
