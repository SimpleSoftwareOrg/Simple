#include "ctest/ctest.h"
#include "lib/view/findlist/tests/findlist_kit.h"

static uint32_t choose_pages;
static uint32_t choose_runs;

static bool choose_safe(const findlist_lists *lists, uint32_t index) {
    const findlist_row *row = &findlist_kit_rows.rows[index];
    findlist_choice choice = findlist_kit_choose(lists, findlist_kit_key(index));
    bool dangerous = row->source == FINDLIST_DO && !lists->actions[row->number].can_be_undone;
    choose_pages += choice.deed == FINDLIST_OPEN_PAGE ? 1u : 0u;
    choose_runs += choice.deed == FINDLIST_RUN ? 1u : 0u;
    if (!dangerous) return choice.deed != FINDLIST_NOTHING && choice.deed != FINDLIST_OPEN_PAGE && core_str_eq(choice.name, row->name);
    if (choice.deed == FINDLIST_NOTHING) return lists->actions[row->number].page.len == 0 && choice.name.len == 0;
    return choice.deed == FINDLIST_OPEN_PAGE && core_str_eq(choice.name, lists->actions[row->number].page);
}

static void t_the_dangerous_one_opens_its_page(ctest_t *test) {
    static const char *const typed[] = {"release to everybody", "delete a request", "empty the archive", "re", "d", "e", "s", ""};
    core_str_t used[] = {findlist_kit_text("do release_all"), findlist_kit_text("do delete_request"), findlist_kit_text("do lost_page")};
    findlist_lists lists = findlist_kit_lists(&findlist_kit_lead);
    lists.used = used;
    lists.used_count = 3;
    for (uint32_t index = 0; index < sizeof typed / sizeof typed[0]; index++) {
        CHECK(test, findlist_kit_find(&lists, typed[index]));
        CHECK(test, findlist_kit_rows.count != 0);
        for (uint32_t row = 0; row < findlist_kit_rows.count; row++) CHECK(test, choose_safe(&lists, row));
    }
    CHECK(test, choose_pages >= 6 && choose_runs >= 6);
    findlist_choice choice = findlist_kit_choose(&lists, "do release_all");
    CHECK_EQ_U64(test, choice.deed, FINDLIST_OPEN_PAGE);
    CHECK(test, findlist_kit_is(choice.name, "release_page"));
    CHECK(test, findlist_kit_is(choice.arguments, "release=12"));
}

static void t_a_dangerous_one_without_a_page_does_nothing(ctest_t *test) {
    findlist_lists lists = findlist_kit_lists(&findlist_kit_lead);
    findlist_choice choice = findlist_kit_choose(&lists, "do lost_page");
    CHECK_EQ_U64(test, choice.deed, FINDLIST_NOTHING);
    CHECK_EQ_U64(test, choice.name.len + choice.reason.len, 0);
}

static void t_a_key_becomes_the_action_with_its_arguments(ctest_t *test) {
    findlist_lists lists = findlist_kit_lists(&findlist_kit_lead);
    CHECK(test, findlist_kit_find(&lists, "stop rel"));
    CHECK_EQ_STR(test, findlist_kit_key(0), "do stop_release");
    findlist_choice choice = findlist_kit_choose(&lists, findlist_kit_key(0));
    CHECK_EQ_U64(test, choice.deed, FINDLIST_RUN);
    CHECK(test, findlist_kit_is(choice.name, "stop_release"));
    CHECK(test, findlist_kit_is(choice.arguments, "release=12"));
}

static void t_one_name_in_four_lists_is_four_keys(ctest_t *test) {
    findlist_lists lists = findlist_kit_lists(&findlist_kit_lead);
    lists.found = findlist_kit_hits();
    CHECK_EQ_U64(test, findlist_kit_choose(&lists, "do stop_release").deed, FINDLIST_RUN);
    CHECK_EQ_U64(test, findlist_kit_choose(&lists, "found stop_release").deed, FINDLIST_OPEN_FOUND);
    CHECK_EQ_U64(test, findlist_kit_choose(&lists, "go releases").deed, FINDLIST_OPEN_SCREEN);
    CHECK_EQ_U64(test, findlist_kit_choose(&lists, "panel releases").deed, FINDLIST_OPEN_PANEL);
    CHECK(test, findlist_kit_is(findlist_kit_choose(&lists, "found stop_release").name, "stop_release"));
    CHECK_EQ_U64(test, findlist_kit_choose(&lists, "found request9").deed, FINDLIST_NOTHING);
}

static void t_a_key_that_is_not_exact_does_nothing(ctest_t *test) {
    static const char *const keys[] = {"",           " ",           "do",          "do ",          "stop_release",   " stop_release",
                                       "do  stop_release", "do stop_release ", "Do stop_release", "do stop_releas", "do stop_release2", "last stop_release"};
    findlist_lists lists = findlist_kit_lists(&findlist_kit_lead);
    for (uint32_t index = 0; index < sizeof keys / sizeof keys[0]; index++) {
        CHECK_EQ_U64(test, findlist_kit_choose(&lists, keys[index]).deed, FINDLIST_NOTHING);
    }
}

static void t_a_name_that_stands_twice_or_is_empty_does_nothing(ctest_t *test) {
    static findlist_action actions[2];
    actions[0] = (findlist_action){.name = findlist_kit_text("same"), .right = FINDLIST_KIT_LEAD, .can_be_undone = true};
    actions[1] = actions[0];
    findlist_lists lists = findlist_kit_actions(actions, 2);
    CHECK_EQ_U64(test, findlist_kit_choose(&lists, "do same").deed, FINDLIST_NOTHING);
    lists.action_count = 1;
    CHECK_EQ_U64(test, findlist_kit_choose(&lists, "do same").deed, FINDLIST_RUN);
    actions[0].name.len = 0;
    CHECK_EQ_U64(test, findlist_kit_choose(&lists, "do ").deed, FINDLIST_NOTHING);
}

CTEST_SUITE("findlist_choose", {"the_dangerous_one_opens_its_page", t_the_dangerous_one_opens_its_page},
            {"a_dangerous_one_without_a_page_does_nothing", t_a_dangerous_one_without_a_page_does_nothing},
            {"a_key_becomes_the_action_with_its_arguments", t_a_key_becomes_the_action_with_its_arguments},
            {"one_name_in_four_lists_is_four_keys", t_one_name_in_four_lists_is_four_keys},
            {"a_key_that_is_not_exact_does_nothing", t_a_key_that_is_not_exact_does_nothing},
            {"a_name_that_stands_twice_or_is_empty_does_nothing", t_a_name_that_stands_twice_or_is_empty_does_nothing})
