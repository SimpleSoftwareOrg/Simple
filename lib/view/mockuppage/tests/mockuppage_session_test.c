#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/mockuppage/round_expected.h"
#include "lib/view/mockuppage/tests/mockuppage_kit.h"

static char session_bytes[MOCKUPPAGE_KIT_BYTES];
static core_buf_t session_text;

static void session_show(ctest_t *test) {
    CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_OK);
    core_buf_put_str(&session_text, core_str_from_cstr(mockuppage_kit_sent()));
}

static void session_mark(ctest_t *test) {
    CHECK_EQ_I64(test, mockuppage_kit_look("mark"), MOCKUPPAGE_LOOKED);
    session_show(test);
    CHECK_EQ_I64(test, mockuppage_kit_place("m2_pay", 500, 800), MOCKUPPAGE_PLACED);
    session_show(test);
    CHECK_EQ_I64(test, mockuppage_kit_keep("Too small"), MOCKUPPAGE_KEPT);
    session_show(test);
    CHECK_EQ_I64(test, mockuppage_kit_look("mark"), MOCKUPPAGE_LOOKED);
    session_show(test);
}

static void session_answer(ctest_t *test) {
    CHECK_EQ_I64(test, mockuppage_kit_tap("m1_pay"), MOCKUPPAGE_MOVED);
    session_show(test);
    CHECK(test, mockuppage_kit_answer(3, 2000, true));
    session_show(test);
}

static void session_again(ctest_t *test, mockuppage_kit *kit) {
    static mockuppage_row rows[] = {
        {.place = {.across = 500, .down = 800}, .number = 1, .variant = 2, .width = 640, .fate = MOCKUPPAGE_CHANGED},
        {.place = {.across = 500, .down = 100}, .number = 2, .variant = 1, .width = 390, .fate = MOCKUPPAGE_OPEN}};
    rows[0].text = core_str_from_cstr("Too small");
    rows[0].part = core_str_from_cstr("pay");
    rows[1].text = core_str_from_cstr("Say it in Bulgarian");
    rows[1].part = core_str_from_cstr("title");
    rows[0].screen = rows[1].screen = core_str_from_cstr("cart");
    kit->opening.rows = rows;
    kit->opening.row_count = 2;
    CHECK(test, mockuppage_begin(&kit->state, &kit->opening));
    mockuppage_kit_ask(34);
    session_show(test);
}

static void session_choose(ctest_t *test) {
    CHECK(test, mockuppage_kit_answer(1, 2000, false));
    session_show(test);
    CHECK(test, mockuppage_kit_answer(1, 2000, true));
    session_show(test);
}

static void t_a_whole_round_is_pinned_byte_for_byte(ctest_t *test) {
    mockuppage_kit *kit;
    CHECK(test, core_buf_init(&session_text, session_bytes, sizeof session_bytes));
    CHECK(test, mockuppage_kit_round(2));
    kit = mockuppage_kit_now();
    session_show(test);
    session_mark(test);
    session_answer(test);
    CHECK_EQ_U64(test, kit->given.action, 43);
    CHECK_EQ_U64(test, kit->given.remarks, 1);
    session_again(test, kit);
    session_choose(test);
    CHECK_EQ_U64(test, kit->given.action, 41);
    CHECK_EQ_U64(test, kit->given.remarks, 0);
    CHECK_EQ_STR(test, core_buf_cstr(&session_text), (const char *)round_expected);
}

static void t_the_same_page_sends_nothing(ctest_t *test) {
    CHECK(test, mockuppage_kit_round(2));
    CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, mockuppage_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, mockuppage_kit_sent(), "");
}

CTEST_SUITE("mockuppage_session",
            {"a_whole_round_is_pinned_byte_for_byte", t_a_whole_round_is_pinned_byte_for_byte},
            {"the_same_page_sends_nothing", t_the_same_page_sends_nothing})
