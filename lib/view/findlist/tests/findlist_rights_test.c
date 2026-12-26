#include "ctest/ctest.h"
#include "lib/view/findlist/tests/findlist_kit.h"

static uint32_t rights_asked[FINDLIST_KIT_ACTIONS];

static findlist_answer rights_count(const void *person, const findlist_action *action) {
    const findlist_lists lists = findlist_kit_lists(&findlist_kit_lead);
    rights_asked[action - lists.actions]++;
    return findlist_kit_may(person, action);
}

static findlist_answer rights_strange(const void *person, const findlist_action *action) {
    findlist_answer answer = findlist_kit_may(person, action);
    answer.right = (findlist_right)3;
    return answer;
}

static bool rights_shown(const char *title) {
    for (uint32_t index = 0; index < findlist_kit_rows.count; index++) {
        if (findlist_kit_is(findlist_kit_rows.rows[index].title, title)) return true;
    }
    return false;
}

static void t_what_i_may_not_do_is_not_there(ctest_t *test) {
    core_str_t used[] = {findlist_kit_text("do stop_release")};
    findlist_lists lists = findlist_kit_lists(&findlist_kit_worker);
    lists.used = used;
    lists.used_count = 1;
    static const char *const typed[] = {"stop the release", "Stop the release", "stop rel", "s", "halt", ""};
    for (uint32_t index = 0; index < sizeof typed / sizeof typed[0]; index++) {
        CHECK(test, findlist_kit_find(&lists, typed[index]));
        CHECK(test, !rights_shown("Stop the release"));
        CHECK_EQ_U64(test, findlist_kit_rows.left_out, 0);
    }
    CHECK(test, findlist_kit_find(&lists, "stop the release"));
    CHECK_EQ_U64(test, findlist_kit_rows.count, 0);
    lists.person = &findlist_kit_lead;
    CHECK(test, findlist_kit_find(&lists, "stop the release"));
    CHECK(test, rights_shown("Stop the release"));
}

static void t_the_press_asks_again_and_tells_nothing(ctest_t *test) {
    findlist_lists lists = findlist_kit_lists(&findlist_kit_lead);
    CHECK_EQ_U64(test, findlist_kit_choose(&lists, "do stop_release").deed, FINDLIST_RUN);
    lists.person = &findlist_kit_worker;
    findlist_choice choice = findlist_kit_choose(&lists, "do stop_release");
    CHECK_EQ_U64(test, choice.deed, FINDLIST_NOTHING);
    CHECK_EQ_U64(test, choice.name.len + choice.arguments.len + choice.reason.len, 0);
}

static void t_what_is_not_possible_now_is_grey_with_the_reason(ctest_t *test) {
    static const findlist_kit_person person = {
        .rights = FINDLIST_KIT_LEAD | FINDLIST_KIT_WORKER, .later = FINDLIST_KIT_LEAD, .reason = "no release is on its way"};
    core_str_t used[] = {findlist_kit_text("do stop_release")};
    findlist_lists lists = findlist_kit_lists(&person);
    lists.used = used;
    lists.used_count = 1;
    static const char *const typed[] = {"stop", ""};
    for (uint32_t index = 0; index < 2; index++) {
        CHECK(test, findlist_kit_find(&lists, typed[index]));
        CHECK(test, findlist_kit_is(findlist_kit_rows.rows[0].title, "Stop the release"));
        CHECK(test, findlist_kit_rows.rows[0].grey);
        CHECK(test, findlist_kit_is(findlist_kit_rows.rows[0].note, "no release is on its way"));
        CHECK(test, !findlist_kit_rows.rows[1].grey);
    }
    findlist_choice choice = findlist_kit_choose(&lists, "do stop_release");
    CHECK_EQ_U64(test, choice.deed, FINDLIST_NOTHING);
    CHECK_EQ_U64(test, choice.name.len, 0);
    CHECK(test, findlist_kit_is(choice.reason, "no release is on its way"));
    CHECK_EQ_U64(test, findlist_kit_choose(&lists, "do release_all").deed, FINDLIST_NOTHING);
}

static void t_without_a_clear_yes_there_is_no_action(ctest_t *test) {
    findlist_lists lists = findlist_kit_lists(&findlist_kit_lead);
    lists.may = NULL;
    CHECK(test, findlist_kit_find(&lists, "stop"));
    CHECK_EQ_U64(test, findlist_kit_rows.count, 0);
    CHECK_EQ_U64(test, findlist_kit_choose(&lists, "do stop_release").deed, FINDLIST_NOTHING);
    lists.may = rights_strange;
    CHECK(test, findlist_kit_find(&lists, "stop"));
    CHECK_EQ_U64(test, findlist_kit_rows.count, 0);
    CHECK_EQ_U64(test, findlist_kit_choose(&lists, "do stop_release").deed, FINDLIST_NOTHING);
}

static void t_each_action_that_fits_is_asked_for_once(ctest_t *test) {
    findlist_lists lists = findlist_kit_lists(&findlist_kit_lead);
    lists.may = rights_count;
    CHECK(test, findlist_kit_find(&lists, "stop"));
    for (uint32_t index = 0; index < FINDLIST_KIT_ACTIONS; index++) {
        CHECK_EQ_U64(test, rights_asked[index], index == 0 || index == 1 || index == 6 ? 1 : 0);
    }
}

CTEST_SUITE("findlist_rights", {"what_i_may_not_do_is_not_there", t_what_i_may_not_do_is_not_there},
            {"the_press_asks_again_and_tells_nothing", t_the_press_asks_again_and_tells_nothing},
            {"what_is_not_possible_now_is_grey_with_the_reason", t_what_is_not_possible_now_is_grey_with_the_reason},
            {"without_a_clear_yes_there_is_no_action", t_without_a_clear_yes_there_is_no_action},
            {"each_action_that_fits_is_asked_for_once", t_each_action_that_fits_is_asked_for_once})
