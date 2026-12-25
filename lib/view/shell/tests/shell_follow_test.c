#include "ctest/ctest.h"
#include "lib/view/shell/tests/shell_kit.h"

static shell_screens follow_before;

static core_str_t follow_str(const char *text) {
    return core_str_from_cstr(text);
}

static void t_a_new_standard_reaches_a_person_without_changes(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_change("screen open 2"), SHELL_DONE);
    kit->standards[2] = kit->standards[1];
    kit->standards[1] = (shell_standard){.key = follow_str("night"), .name = follow_str("Night"), .layout = follow_str("tabs(alarms)")};
    kit->standards[2].layout = follow_str("tabs(cost,alarms)");
    kit->standard_count = 3;
    CHECK(test, shell_kit_follow());
    CHECK_EQ_U64(test, kit->screens.count, 3);
    CHECK_EQ_U64(test, kit->screens.open, 2);
    CHECK_EQ_U64(test, kit->screens.revision, 3);
    CHECK_EQ_STR(test, kit->screens.rows[1].name, "Night");
    CHECK_EQ_STR(test, shell_kit_layout(2), "tabs(cost,alarms)");
    CHECK(test, !kit->screens.rows[2].look);
    CHECK(test, shell_kit_follow());
    CHECK_EQ_U64(test, kit->screens.revision, 3);
}

static void t_a_person_with_changes_keeps_them_and_is_told(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_change("close cost"), SHELL_DONE);
    kit->standards[0].layout = follow_str("tabs(runs,cost,alarms)");
    kit->standards[1].layout = follow_str("tabs(cost,alarms)");
    CHECK(test, shell_kit_follow());
    CHECK_EQ_STR(test, shell_kit_layout(0), "tabs(runs)");
    CHECK_EQ_STR(test, shell_kit_layout(1), "tabs(cost,alarms)");
    CHECK(test, kit->screens.rows[0].look && !kit->screens.rows[1].look);
    CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, shell_kit_data("/shell/look"), "[{\"words\":\"The standard has changed: look\"}]");
    CHECK_EQ_I64(test, shell_kit_change("standard"), SHELL_DONE);
    CHECK_EQ_STR(test, shell_kit_layout(0), "tabs(runs,cost,alarms)");
    CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, shell_kit_data("/shell/look"), "[]");
    CHECK_EQ_I64(test, shell_kit_change("undo"), SHELL_DONE);
    CHECK_EQ_STR(test, shell_kit_layout(0), "tabs(runs)");
    CHECK(test, kit->screens.rows[0].own && !kit->screens.rows[0].look);
}

static void t_a_change_taken_back_is_no_change(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_change("open cost"), SHELL_DONE);
    CHECK_EQ_I64(test, shell_kit_change("add alarms"), SHELL_DONE);
    CHECK(test, kit->screens.rows[0].own);
    CHECK_EQ_I64(test, shell_kit_change("undo"), SHELL_DONE);
    CHECK(test, !kit->screens.rows[0].own);
    kit->standards[0].layout = follow_str("tabs(alarms)");
    CHECK(test, shell_kit_follow());
    CHECK_EQ_STR(test, shell_kit_layout(0), "tabs(alarms)");
    CHECK(test, !kit->screens.rows[0].look);
}

static void t_undo_past_a_new_standard_stays_a_change(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_change("close cost"), SHELL_DONE);
    kit->standards[0].layout = follow_str("tabs(alarms)");
    CHECK(test, shell_kit_follow());
    CHECK_EQ_I64(test, shell_kit_change("undo"), SHELL_DONE);
    CHECK_EQ_STR(test, shell_kit_layout(0), "tabs(runs,cost)");
    CHECK(test, kit->screens.rows[0].own && kit->screens.rows[0].look);
}

static void t_a_new_screen_of_the_standard_comes_once(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_change("screen new"), SHELL_DONE);
    kit->standards[2] = (shell_standard){.key = follow_str("night"), .name = follow_str("Night"), .layout = follow_str("tabs(alarms)")};
    kit->standard_count = 3;
    CHECK(test, shell_kit_follow());
    CHECK_EQ_U64(test, kit->screens.count, 4);
    CHECK_EQ_STR(test, kit->screens.rows[3].name, "Night");
    CHECK_EQ_U64(test, kit->screens.open, 2);
    CHECK_EQ_I64(test, shell_kit_change("screen open 4"), SHELL_DONE);
    CHECK_EQ_I64(test, shell_kit_change("screen close"), SHELL_DONE);
    kit->standards[2].layout = follow_str("tabs(alarms,runs)");
    CHECK(test, shell_kit_follow());
    CHECK_EQ_U64(test, kit->screens.count, 3);
    CHECK_EQ_I64(test, shell_kit_change("undo"), SHELL_DONE);
    CHECK_EQ_STR(test, shell_kit_layout(3), "tabs(alarms,runs)");
    CHECK_EQ_I64(test, shell_kit_change("screen close"), SHELL_DONE);
    CHECK_EQ_I64(test, shell_kit_change("add alarms"), SHELL_DONE);
    CHECK(test, shell_kit_follow());
    CHECK_EQ_U64(test, kit->screens.count, 3);
}

static void t_a_screen_the_standard_gave_up_stays_with_changes(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_change("close cost"), SHELL_DONE);
    kit->standards[0] = kit->standards[1];
    kit->standard_count = 1;
    CHECK(test, shell_kit_follow());
    CHECK_EQ_U64(test, kit->screens.count, 2);
    CHECK_EQ_STR(test, shell_kit_layout(0), "tabs(runs)");
    kit = shell_kit_begin();
    kit->standards[0] = kit->standards[1];
    kit->standard_count = 1;
    CHECK(test, shell_kit_follow());
    CHECK_EQ_U64(test, kit->screens.count, 1);
    CHECK_EQ_STR(test, kit->screens.rows[0].name, "Money");
}

static void t_a_screen_the_person_made_does_not_follow(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_change("screen new"), SHELL_DONE);
    CHECK_EQ_I64(test, shell_kit_change("screen copy"), SHELL_DONE);
    kit->standards[0].layout = follow_str("tabs(alarms)");
    CHECK(test, shell_kit_follow());
    CHECK_EQ_STR(test, shell_kit_layout(0), "tabs(alarms)");
    for (uint32_t index = 2; index < 4; index++) {
        CHECK_EQ_STR(test, shell_kit_layout(index), "tabs(runs,cost)");
        CHECK(test, !kit->screens.rows[index].look);
    }
    CHECK_EQ_I64(test, shell_kit_change("close cost"), SHELL_DONE);
    CHECK_EQ_I64(test, shell_kit_change("standard"), SHELL_DONE);
    CHECK_EQ_STR(test, shell_kit_layout(3), "tabs(runs,cost)");
}

static void t_a_closed_screen_comes_again_when_the_standard_had_dropped_it(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_change("screen open 2"), SHELL_DONE);
    CHECK_EQ_I64(test, shell_kit_change("screen close"), SHELL_DONE);
    CHECK_EQ_I64(test, shell_kit_change("close cost"), SHELL_DONE);
    CHECK(test, shell_kit_follow());
    CHECK_EQ_U64(test, kit->screens.count, 1);
    kit->standard_count = 1;
    CHECK(test, shell_kit_follow());
    kit->standard_count = 2;
    CHECK(test, shell_kit_follow());
    CHECK_EQ_U64(test, kit->screens.count, 2);
    CHECK_EQ_STR(test, kit->screens.rows[1].name, "Money");
}

static void t_a_bad_standard_changes_nothing(ctest_t *test) {
    static const shell_standard bad[] = {
        {{"Night", 5}, {"Night", 5}, {"tabs(runs)", 10}}, {{"", 0}, {"Night", 5}, {"tabs(runs)", 10}},      {{"night", 5}, {"", 0}, {"tabs(runs)", 10}},
        {{"night", 5}, {"Night", 5}, {"tabs(", 5}},       {{"runs", 4}, {"Night", 5}, {"tabs(runs)", 10}}, {{"night", 5}, {"Runs", 4}, {"tabs(runs)", 10}},
    };
    shell_kit *kit = shell_kit_begin();
    follow_before = kit->screens;
    kit->standard_count = 3;
    for (size_t index = 0; index < sizeof bad / sizeof *bad; index++) {
        kit->standards[2] = bad[index];
        CHECK(test, !shell_kit_follow());
    }
    kit->standard_count = 0;
    CHECK(test, !shell_kit_follow());
    kit->standard_count = SHELL_SCREENS_MAX + 1;
    CHECK(test, !shell_kit_follow());
    CHECK_EQ_MEM(test, &kit->screens, sizeof kit->screens, &follow_before, sizeof follow_before);
}

CTEST_SUITE("shell_follow",
            {"a_new_standard_reaches_a_person_without_changes", t_a_new_standard_reaches_a_person_without_changes},
            {"a_person_with_changes_keeps_them_and_is_told", t_a_person_with_changes_keeps_them_and_is_told},
            {"a_change_taken_back_is_no_change", t_a_change_taken_back_is_no_change},
            {"undo_past_a_new_standard_stays_a_change", t_undo_past_a_new_standard_stays_a_change},
            {"a_new_screen_of_the_standard_comes_once", t_a_new_screen_of_the_standard_comes_once},
            {"a_screen_the_standard_gave_up_stays_with_changes", t_a_screen_the_standard_gave_up_stays_with_changes},
            {"a_screen_the_person_made_does_not_follow", t_a_screen_the_person_made_does_not_follow},
            {"a_closed_screen_comes_again_when_the_standard_had_dropped_it", t_a_closed_screen_comes_again_when_the_standard_had_dropped_it},
            {"a_bad_standard_changes_nothing", t_a_bad_standard_changes_nothing})
