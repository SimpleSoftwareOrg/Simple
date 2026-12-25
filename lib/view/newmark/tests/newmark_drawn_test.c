#include "ctest/ctest.h"
#include "lib/view/newmark/tests/newmark_kit.h"

static const char drawn_sign[] = "New for you";
static const char drawn_line[] = "New for you: Search by place";
static const char drawn_field[] = "What is not right yet?";

static void t_the_sign_opens_the_card_and_not_now_closes_it(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    CHECK(test, newmark_kit_sees(kit, "Runs"));
    CHECK(test, newmark_kit_sees(kit, drawn_sign));
    CHECK(test, !newmark_kit_sees(kit, drawn_line));
    CHECK(test, !newmark_kit_sees(kit, "Not now"));
    CHECK_EQ_I64(test, newmark_kit_tap(kit, drawn_sign), NEWMARK_OPENED);
    CHECK_EQ_U64(test, kit->view.open, NEWMARK_KIT_QUESTION);
    CHECK(test, newmark_kit_sees(kit, "Search by place"));
    CHECK_EQ_I64(test, newmark_kit_tap(kit, "Not now"), NEWMARK_CLOSED);
    CHECK(test, !newmark_kit_sees(kit, "Search by place"));
    CHECK(test, newmark_kit_sees(kit, drawn_sign));
}

static void t_the_line_is_drawn_and_opens_the_card(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    kit->drawn[0] = core_str_from_cstr("map");
    CHECK(test, !newmark_kit_sees(kit, drawn_sign));
    CHECK(test, newmark_kit_sees(kit, drawn_line));
    CHECK_EQ_I64(test, newmark_kit_tap(kit, drawn_line), NEWMARK_OPENED);
    CHECK_EQ_U64(test, kit->view.open, NEWMARK_KIT_QUESTION);
    CHECK(test, newmark_kit_sees(kit, "Search by place"));
}

static void t_the_remark_field_and_its_button_belong_together(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    CHECK(test, !newmark_kit_sees(kit, drawn_field));
    CHECK_EQ_I64(test, newmark_kit_tap(kit, drawn_sign), NEWMARK_OPENED);
    CHECK(test, newmark_kit_type(kit, drawn_field, "It is slow"));
    CHECK_EQ_I64(test, newmark_kit_tap(kit, "Add this remark"), NEWMARK_KEPT);
    CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/remark"), "\"It is slow\"");
    CHECK_EQ_STR(test, newmark_kit_link(kit, "To more people"), "no button");
}

static void t_both_links_are_drawn_with_what_follows(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    kit->changes[0].elsewhere = core_str_from_cstr("https://factory.example/");
    CHECK_EQ_I64(test, newmark_kit_tap(kit, drawn_sign), NEWMARK_OPENED);
    CHECK_EQ_STR(test, newmark_kit_link(kit, "To more people"), "https://factory.example/?open=77-more");
    CHECK_EQ_STR(test, newmark_kit_link(kit, "Send back"), "https://factory.example/?open=77-back");
    CHECK_EQ_I64(test, newmark_kit_tap(kit, "To more people"), NEWMARK_NOTHING);
    CHECK(test, newmark_kit_sees(kit, "Off for you again, the others never had it."));
    CHECK(test, newmark_kit_sees(kit,
                                 "Then 10 of 100 people. Everybody after a day in which no figure got worse, "
                                 "or when somebody of the team says so with a passkey."));
    CHECK(test, !newmark_kit_sees(kit, drawn_field));
    CHECK_EQ_I64(test, newmark_kit_tap(kit, "Not now"), NEWMARK_CLOSED);
}

static void t_what_happened_is_drawn(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    kit->changes[0].state = NEWMARK_FURTHER;
    CHECK(test, newmark_kit_sees(kit, "Goes to more people: Search by place"));
    CHECK(test, !newmark_kit_sees(kit, drawn_sign));
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_ALREADY);
    CHECK(test, newmark_kit_sees(kit, "Already answered: Search by place"));
}

static void t_a_resting_mark_takes_no_press(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    kit->marks.busy = true;
    CHECK(test, newmark_kit_sees(kit, drawn_sign));
    CHECK_EQ_I64(test, newmark_kit_tap(kit, drawn_sign), NEWMARK_NOTHING);
    kit->drawn[0] = core_str_from_cstr("map");
    CHECK(test, newmark_kit_sees(kit, drawn_line));
    CHECK_EQ_I64(test, newmark_kit_tap(kit, drawn_line), NEWMARK_NOTHING);
    kit->marks.busy = false;
    CHECK_EQ_I64(test, newmark_kit_tap(kit, drawn_line), NEWMARK_OPENED);
}

CTEST_SUITE("newmark_drawn",
            {"the_sign_opens_the_card_and_not_now_closes_it", t_the_sign_opens_the_card_and_not_now_closes_it},
            {"the_line_is_drawn_and_opens_the_card", t_the_line_is_drawn_and_opens_the_card},
            {"the_remark_field_and_its_button_belong_together", t_the_remark_field_and_its_button_belong_together},
            {"both_links_are_drawn_with_what_follows", t_both_links_are_drawn_with_what_follows},
            {"what_happened_is_drawn", t_what_happened_is_drawn},
            {"a_resting_mark_takes_no_press", t_a_resting_mark_takes_no_press})
