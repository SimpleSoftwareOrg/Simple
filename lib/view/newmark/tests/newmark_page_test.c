#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/newmark/tests/newmark_kit.h"

static const char page_line[] = "[{\"question\":\"77\",\"words\":\"New for you: Search by place\",\"ready\":true}]";

static core_str_t page_words(const char *words) {
    return core_str_from_cstr(words);
}

static void t_a_closed_panel_moves_the_mark_to_the_line(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    for (uint32_t round = 0; round < 2; round++) {
        kit->drawn[0] = page_words("search");
        CHECK(test, newmark_kit_says(kit, "\"id\":\"searchC_new\""));
        CHECK(test, newmark_kit_says(kit, "\"New for you\""));
        CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/lines"), "[]");
        kit->drawn[0] = page_words("map");
        CHECK(test, !newmark_kit_says(kit, "C_new\""));
        CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/lines"), page_line);
    }
    kit->drawn[0] = page_words("search");
    kit->changes[0].place_count = 0;
    CHECK(test, !newmark_kit_says(kit, "C_new\""));
    CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/lines"), page_line);
}

static void t_answered_on_another_device(ctest_t *test) {
    static const char *const words[] = {"", "Goes to more people", "Off for you again", "Taken back by itself"};
    newmark_kit *kit = newmark_kit_start();
    for (uint32_t state = NEWMARK_FURTHER; state <= NEWMARK_STOPPED; state++) {
        kit = newmark_kit_start();
        CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_OPENED);
        kit->changes[0].state = state;
        CHECK(test, !newmark_kit_says(kit, "C_new\""));
        CHECK(test, strstr(newmark_kit_data(kit, "/newmark/news"), words[state]) != NULL);
        CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/lines"), "[]");
        CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/card"), "[]");
        CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_ALREADY);
        CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/news"), "[{\"words\":\"Already answered: Search by place\"}]");
    }
    kit->given = (answerbar_given){.person = NEWMARK_KIT_ASH, .work = NEWMARK_KIT_QUESTION, .action = NEWMARK_BACK};
    CHECK_EQ_I64(test, newmark_kit_answer(kit), NEWMARK_ALREADY);
    CHECK(test, newmark_kit_no_record(kit));
    kit->marks.change_count = 0;
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_NOTHING);
    CHECK(test, !newmark_any(&kit->marks));
}

static void t_a_link_holds_no_name(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    kit->changes[0].elsewhere = page_words("https://factory.example/");
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_OPENED);
    CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/card"),
                 "[{\"says\":\"Search by place\",\"question\":\"77\",\"links\":["
                 "{\"words\":\"To more people\",\"follows\":\"Then 10 of 100 people. Everybody after a day in which no figure got worse, "
                 "or when somebody of the team says so with a passkey.\",\"url\":\"https://factory.example/?open=77-more\"},"
                 "{\"words\":\"Send back\",\"follows\":\"Off for you again, the others never had it.\","
                 "\"url\":\"https://factory.example/?open=77-back\"}],\"remark\":[]}]");
}

static void t_not_now_closes_and_the_sign_stays(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/card"), "[]");
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_OPENED);
    CHECK(test, newmark_kit_show(kit, 0));
    CHECK_EQ_I64(test, newmark_kit_bar(kit, 1, false, 600), ANSWERBAR_CHOSEN);
    CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/card"),
                 "[{\"says\":\"Search by place\",\"question\":\"77\",\"links\":[],\"remark\":[{\"question\":\"77\"}]}]");
    CHECK_EQ_I64(test, newmark_kit_press(kit, "newmark.close", "{\"question\":\"78\"}"), NEWMARK_NOTHING);
    CHECK_EQ_I64(test, newmark_kit_press(kit, "newmark.close", "{\"question\":\"77\"}"), NEWMARK_CLOSED);
    CHECK(test, !newmark_kit_show(kit, 700));
    CHECK_EQ_I64(test, kit->bar.phase, ANSWERBAR_EMPTY);
    CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/card"), "[]");
    CHECK(test, newmark_kit_says(kit, "\"id\":\"searchC_new\""));
}

static void t_another_decision_in_the_bar_rests_the_sign(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    CHECK(test, !newmark_kit_says(kit, "\"condition\":false"));
    kit->marks.busy = true;
    CHECK(test, newmark_kit_says(kit, "\"condition\":false"));
    CHECK_EQ_I64(test, newmark_kit_open(kit), NEWMARK_BUSY);
    kit->view.open = NEWMARK_KIT_QUESTION;
    CHECK(test, !newmark_kit_show(kit, 0));
    CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/card"), "[]");
    kit->drawn[0] = page_words("map");
    CHECK(test, strstr(newmark_kit_data(kit, "/newmark/lines"), "\"ready\":false") != NULL);
}

static void page_foreign(ctest_t *test, newmark_kit *kit) {
    const answerbar_decision other = {.work = 900,
                                      .shown = {9},
                                      .answers = {{.words = page_words("Pay"), .follows = page_words("The bill is paid."), .action = 1}},
                                      .count = 1,
                                      .silence = page_words("nothing is paid.")};
    answerbar_moment moment = {.person = NEWMARK_KIT_ASH, .now = NEWMARK_KIT_START, .fresh = {.bytes = {9}}, .newest = {9}};
    CHECK(test, answerbar_show(&kit->bar, &other, &moment));
    const answerbar_press press = {.number = kit->bar.number, .slot = 1};
    moment.now += 600;
    CHECK_EQ_I64(test, answerbar_take(&kit->bar, &press, &moment, &kit->given), ANSWERBAR_CHOSEN);
}

static void t_a_decision_of_another_area_keeps_the_bar(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    page_foreign(test, kit);
    kit->marks.busy = true;
    CHECK(test, !newmark_kit_show(kit, 700));
    kit->view.open = NEWMARK_KIT_QUESTION;
    CHECK(test, !newmark_kit_show(kit, 800));
    CHECK_EQ_I64(test, newmark_kit_bar(kit, 1, true, 2000), ANSWERBAR_NOTHING);
    CHECK_EQ_I64(test, kit->bar.phase, ANSWERBAR_ASKING);
    CHECK_EQ_U64(test, kit->bar.work, 900);
    CHECK_EQ_U64(test, kit->bar.chosen, 1);
    kit->view.open = 0;
    kit->marks.busy = false;
    CHECK(test, !newmark_kit_show(kit, 2100));
    CHECK_EQ_I64(test, kit->bar.phase, ANSWERBAR_EMPTY);
}

static void t_two_changes_at_one_place(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    newmark_kit_add(kit, 78, "Faster", "search");
    CHECK(test, newmark_kit_says(kit, "\"context\":{\"question\":\"77\"}"));
    CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/lines"), "[{\"question\":\"78\",\"words\":\"New for you: Faster\",\"ready\":true}]");
    kit->changes[0].state = NEWMARK_FURTHER;
    CHECK(test, newmark_kit_says(kit, "\"context\":{\"question\":\"78\"}"));
    CHECK_EQ_STR(test, newmark_kit_data(kit, "/newmark/lines"), "[]");
}

static void t_four_changes_at_a_time(ctest_t *test) {
    newmark_kit *kit = newmark_kit_start();
    newmark_kit_add(kit, 78, "Two", "");
    newmark_kit_add(kit, 79, "Three", "");
    newmark_kit_add(kit, 80, "Four", "");
    newmark_kit_add(kit, 81, "Five", "");
    CHECK(test, strstr(newmark_kit_data(kit, "/newmark/lines"), "\"80\"") != NULL);
    CHECK(test, strstr(newmark_kit_data(kit, "/newmark/lines"), "\"81\"") == NULL);
    CHECK_EQ_I64(test, newmark_kit_press(kit, "newmark.open", "{\"question\":\"81\"}"), NEWMARK_NOTHING);
    kit->changes[1].person = 8;
    CHECK(test, strstr(newmark_kit_data(kit, "/newmark/lines"), "\"81\"") != NULL);
}

static void t_the_largest_page_fits(ctest_t *test) {
    static char says[NEWMARK_SAYS_MAX + 1];
    static char address[] = "https://aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa/";
    newmark_kit *kit = newmark_kit_start();
    memset(says, '"', NEWMARK_SAYS_MAX);
    kit->marks.change_count = 0;
    for (uint32_t index = 0; index < NEWMARK_CHANGES_MAX; index++) newmark_kit_add(kit, UINT64_MAX - index, says, "");
    kit->changes[0].elsewhere = page_words(address);
    kit->changes[0].reach = UINT32_MAX;
    kit->changes[0].reach_of = UINT32_MAX;
    kit->view = (newmark_view){.open = UINT64_MAX, .remark_bytes = NEWMARK_REMARK_MAX, .too_long = true};
    memset(kit->view.remark, 1, sizeof kit->view.remark);
    CHECK_EQ_U64(test, kit->changes[0].elsewhere.len, NEWMARK_ADDRESS_MAX);
    CHECK(test, newmark_kit_says(kit, "-more"));
    CHECK_EQ_U64(test, strlen(newmark_kit_data(kit, "/newmark/remark")), 12002);
}

CTEST_SUITE("newmark_page",
            {"a_closed_panel_moves_the_mark_to_the_line", t_a_closed_panel_moves_the_mark_to_the_line},
            {"answered_on_another_device", t_answered_on_another_device},
            {"a_link_holds_no_name", t_a_link_holds_no_name},
            {"not_now_closes_and_the_sign_stays", t_not_now_closes_and_the_sign_stays},
            {"another_decision_in_the_bar_rests_the_sign", t_another_decision_in_the_bar_rests_the_sign},
            {"a_decision_of_another_area_keeps_the_bar", t_a_decision_of_another_area_keeps_the_bar},
            {"two_changes_at_one_place", t_two_changes_at_one_place},
            {"four_changes_at_a_time", t_four_changes_at_a_time},
            {"the_largest_page_fits", t_the_largest_page_fits})
