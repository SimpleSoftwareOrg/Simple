#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/mockuppage/tests/mockuppage_kit.h"

enum { BEGIN_BAD = 9 };

static mockuppage_row begin_row(const char *text, uint32_t number) {
    return (mockuppage_row){.text = core_str_from_cstr(text), .part = core_str_from_cstr("pay"), .screen = core_str_from_cstr("cart"),
                            .place = {.across = 500, .down = 800}, .number = number, .variant = 2, .width = 640, .fate = MOCKUPPAGE_OPEN};
}

static bool begin_with(const mockuppage_row *rows, uint32_t count) {
    mockuppage_kit *kit = mockuppage_kit_now();
    kit->opening.rows = rows;
    kit->opening.row_count = count;
    return mockuppage_begin(&kit->state, &kit->opening);
}

static void t_two_small_proposals_stand_beside_each_other(ctest_t *test) {
    const mockuppage_kit *kit = mockuppage_kit_now();
    CHECK(test, mockuppage_kit_round(2));
    CHECK_EQ_U64(test, kit->state.variant, 1);
    CHECK_EQ_U64(test, kit->state.second, 2);
    CHECK_EQ_U64(test, kit->state.next, 1);
    CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, mockuppage_kit_kind("LookShown"), "Compare");
    CHECK_EQ_STR(test, mockuppage_kit_prop("LookShown", "children"), "[\"LookSide1\",\"LookSide2\"]");
    CHECK_EQ_STR(test, mockuppage_kit_prop("LookShown", "labels"), "[\"Proposal A\",\"Proposal B\"]");
}

static void t_one_proposal_shows_no_empty_half(ctest_t *test) {
    CHECK(test, mockuppage_kit_round(1));
    CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, mockuppage_kit_kind("LookShown"), "Column");
    CHECK_EQ_STR(test, mockuppage_kit_prop("LookShown", "children"), "[\"LookSide1\"]");
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/proposals"), "[]");
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/notes"), "[]");
    CHECK_EQ_I64(test, mockuppage_kit_look("pair 1"), MOCKUPPAGE_REFUSED);
    CHECK_EQ_I64(test, mockuppage_kit_look("only 2"), MOCKUPPAGE_REFUSED);
}

static void t_a_phone_shows_one_with_a_switch(ctest_t *test) {
    mockuppage_kit *kit = mockuppage_kit_now();
    CHECK(test, mockuppage_kit_round(2));
    kit->opening.phone = true;
    kit->opening.window = 390;
    CHECK(test, mockuppage_begin(&kit->state, &kit->opening));
    CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, mockuppage_kit_kind("LookShown"), "Column");
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/proposals"),
                 "[{\"words\":\"Only A (shown)\",\"view\":\"only 1\"},{\"words\":\"Only B\",\"view\":\"only 2\"}]");
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/notes"), "[]");
    CHECK_EQ_I64(test, mockuppage_kit_look("pair 1"), MOCKUPPAGE_REFUSED);
}

static void t_old_remarks_keep_their_numbers(ctest_t *test) {
    const mockuppage_kit *kit = mockuppage_kit_now();
    static mockuppage_row rows[2];
    rows[0] = begin_row("a", 3);
    rows[1] = begin_row("b", 7);
    CHECK(test, mockuppage_kit_round(2));
    rows[1].screen = core_str_from_cstr("gone");
    CHECK(test, begin_with(rows, 2));
    CHECK_EQ_U64(test, kit->state.next, 8);
    CHECK_EQ_U64(test, mockuppage_new_remarks(&kit->state), 0);
    CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/remarks"),
                 "[{\"words\":\"3. Proposal B, cart, pay: a (still open)\",\"acts\":[]},"
                 "{\"words\":\"7. Proposal B, a page that is gone, pay: b (still open)\",\"acts\":[]}]");
    CHECK_EQ_STR(test, mockuppage_kit_data("/look/marks2"), "[{\"x\":500,\"y\":800,\"number\":3,\"tone\":\"warning\"}]");
}

static void t_a_bad_row_opens_nothing(ctest_t *test) {
    static mockuppage_row rows[BEGIN_BAD];
    CHECK(test, mockuppage_kit_round(2));
    for (uint32_t index = 0; index < BEGIN_BAD; index++) rows[index] = begin_row("a", 1);
    rows[0].text = core_str_from_cstr(" ");
    rows[1].number = 0;
    rows[2].number = UINT32_MAX;
    rows[3].variant = 0;
    rows[4].variant = 4;
    rows[5].place.across = 1001;
    rows[6].place.down = 1001;
    rows[7].width = 0;
    rows[8].width = 65537;
    for (uint32_t index = 0; index < BEGIN_BAD; index++) {
        CHECK(test, !begin_with(&rows[index], 1));
        CHECK_EQ_U64(test, mockuppage_kit_now()->state.variant, 0);
        CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_BAD_ARG);
    }
}

static void t_equal_numbers_and_a_41st_row_are_refused(ctest_t *test) {
    static mockuppage_row rows[MOCKUPPAGE_REMARKS_MAX + 1];
    CHECK(test, mockuppage_kit_round(2));
    for (uint32_t index = 0; index <= MOCKUPPAGE_REMARKS_MAX; index++) rows[index] = begin_row("a", index + 1);
    CHECK(test, begin_with(rows, MOCKUPPAGE_REMARKS_MAX));
    CHECK(test, !begin_with(rows, MOCKUPPAGE_REMARKS_MAX + 1));
    rows[1].number = 1;
    CHECK(test, !begin_with(rows, 2));
}

static void t_a_window_has_a_width(ctest_t *test) {
    mockuppage_kit *kit = mockuppage_kit_now();
    CHECK(test, mockuppage_kit_round(2));
    kit->opening.window = 0;
    CHECK(test, !mockuppage_begin(&kit->state, &kit->opening));
    kit->opening.window = 65537;
    CHECK(test, !mockuppage_begin(&kit->state, &kit->opening));
    kit->opening.window = 65536;
    CHECK(test, mockuppage_begin(&kit->state, &kit->opening));
}

CTEST_SUITE("mockuppage_begin",
            {"two_small_proposals_stand_beside_each_other", t_two_small_proposals_stand_beside_each_other},
            {"one_proposal_shows_no_empty_half", t_one_proposal_shows_no_empty_half},
            {"a_phone_shows_one_with_a_switch", t_a_phone_shows_one_with_a_switch},
            {"old_remarks_keep_their_numbers", t_old_remarks_keep_their_numbers},
            {"a_bad_row_opens_nothing", t_a_bad_row_opens_nothing},
            {"equal_numbers_and_a_41st_row_are_refused", t_equal_numbers_and_a_41st_row_are_refused},
            {"a_window_has_a_width", t_a_window_has_a_width})
