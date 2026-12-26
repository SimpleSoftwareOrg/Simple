#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/layoutsheet/tests/layoutsheet_kit.h"

typedef struct bad_line {
    const char *line;
    layoutsheet_reason reason;
    layout_rc layout;
} bad_line;

static const char start[] = "layout tabs(runs,log)\nset cost range week\nset log holds 208\nnote of tomorrow";

static void t_a_line_changes_the_layout(ctest_t *test) {
    CHECK_EQ_STR(test, layoutsheet_kit_after(start, "add cost side left"),
                 "layout left(320:tabs(cost));tabs(runs,log)\nset cost range week\nset log holds 208\nnote of tomorrow");
    CHECK_EQ_STR(test, layoutsheet_kit_after(start, "open log"),
                 "layout tabs(runs,log*)\nset cost range week\nset log holds 208\nnote of tomorrow");
    CHECK_EQ_U64(test, layoutsheet_kit_sheet()->tree.nodes[0].open, 1);
}

static void t_an_unknown_line_survives(ctest_t *test) {
    static const char before[] = "layout tabs(runs,log)\nset cost range year\nnote a\nzoom log 2";
    CHECK_EQ_STR(test, layoutsheet_kit_after(before, "close runs"), "layout tabs(log)\nset cost range year\nnote a\nzoom log 2");
    CHECK_EQ_STR(test, layoutsheet_kit_after(before, "set log holds 7"),
                 "layout tabs(runs,log)\nset cost range year\nset log holds 7\nnote a\nzoom log 2");
}

static void t_a_setting_is_put_in_its_place_or_replaced(ctest_t *test) {
    static const char before[] = "layout tabs(runs)\nset cost range week\nset log_2 holds 5";
    CHECK_EQ_STR(test, layoutsheet_kit_after(before, "set cost range day"), "layout tabs(runs)\nset cost range day\nset log_2 holds 5");
    CHECK_EQ_STR(test, layoutsheet_kit_after(before, "set cost unit money"),
                 "layout tabs(runs)\nset cost range week\nset cost unit money\nset log_2 holds 5");
    CHECK_EQ_STR(test, layoutsheet_kit_after(before, "set log holds 1"),
                 "layout tabs(runs)\nset cost range week\nset log holds 1\nset log_2 holds 5");
    CHECK_EQ_STR(test, layoutsheet_kit_after(before, "set log_3 holds 1"),
                 "layout tabs(runs)\nset cost range week\nset log_2 holds 5\nset log_3 holds 1");
    CHECK_EQ_STR(test, layoutsheet_kit_after("layout tabs(runs)", "set cost unit 12"), "layout tabs(runs)\nset cost unit 12");
}

static void t_a_known_value_replaces_one_of_a_newer_program(ctest_t *test) {
    CHECK_EQ_STR(test, layoutsheet_kit_after("layout tabs(runs)\nset cost range year", "set cost range day"),
                 "layout tabs(runs)\nset cost range day");
    CHECK(test, layoutsheet_kit_sheet()->settings[0].known);
}

static void t_a_closed_panel_keeps_its_settings(ctest_t *test) {
    CHECK_EQ_STR(test, layoutsheet_kit_after("layout tabs(runs,log)\nset log holds 208", "close log"),
                 "layout tabs(runs)\nset log holds 208");
}

static void check_refused(ctest_t *test, const char *sheet, const bad_line *lines, size_t count) {
    for (size_t index = 0; index < count; index++) {
        layoutsheet_fault fault = layoutsheet_kit_change(sheet, lines[index].line);
        CHECK_EQ_I64(test, fault.reason, lines[index].reason);
        CHECK_EQ_I64(test, fault.layout, lines[index].layout);
        CHECK_EQ_STR(test, layoutsheet_kit_text(), "");
        CHECK_EQ_U64(test, layoutsheet_kit_sheet()->tree.panel_count, 0);
        CHECK(test, layoutsheet_closed(layoutsheet_kit_sheet()) == NULL);
    }
}

static void t_a_setting_is_taken_away(ctest_t *test) {
    static const char before[] = "layout tabs(runs)\nset cost range week\nset cost unit 5\nset log holds 0\nnote a";
    CHECK_EQ_STR(test, layoutsheet_kit_after(before, "drop cost range"), "layout tabs(runs)\nset cost unit 5\nset log holds 0\nnote a");
    CHECK_EQ_STR(test, layoutsheet_kit_after(before, "drop cost unit"), "layout tabs(runs)\nset cost range week\nset log holds 0\nnote a");
    CHECK_EQ_STR(test, layoutsheet_kit_after(before, "drop log holds"), "layout tabs(runs)\nset cost range week\nset cost unit 5\nnote a");
    CHECK_EQ_U64(test, layoutsheet_kit_sheet()->setting_count, 2);
    CHECK_EQ_STR(test, layoutsheet_kit_after("layout tabs(runs)\nset cost unit 5", "drop cost unit"), "layout tabs(runs)");
}

static void t_a_setting_the_table_does_not_know_is_taken_away(ctest_t *test) {
    static const char before[] = "layout tabs(runs)\nset cost colour red\nset cost range year";
    CHECK_EQ_STR(test, layoutsheet_kit_after(before, "drop cost colour"), "layout tabs(runs)\nset cost range year");
    CHECK_EQ_STR(test, layoutsheet_kit_after(before, "drop cost range"), "layout tabs(runs)\nset cost colour red");
}

static void t_a_setting_that_is_not_there_is_refused(ctest_t *test) {
    static const char sheet[] = "layout tabs(runs,log)\nset cost range week\nset log_2 holds 5\nset old size 3\ndrop cost unit";
    static const bad_line lines[] = {
        {.line = "drop alarms range", .reason = LAYOUTSHEET_NO_SETTING}, {.line = "drop cost unit", .reason = LAYOUTSHEET_NO_SETTING},
        {.line = "drop cost rang", .reason = LAYOUTSHEET_NO_SETTING},    {.line = "drop log holds", .reason = LAYOUTSHEET_NO_SETTING},
        {.line = "drop log_3 holds", .reason = LAYOUTSHEET_NO_SETTING},  {.line = "drop old size", .reason = LAYOUTSHEET_NO_SETTING},
        {.line = "drop zoom size", .reason = LAYOUTSHEET_NO_SETTING},
    };
    static const bad_line only[] = {{.line = "drop cost range", .reason = LAYOUTSHEET_NO_SETTING}};
    check_refused(test, sheet, lines, sizeof lines / sizeof lines[0]);
    check_refused(test, "layout tabs(cost)", only, 1);
}

static void t_a_drop_line_out_of_form_is_refused(ctest_t *test) {
    static const bad_line lines[] = {
        {.line = "drop", .reason = LAYOUTSHEET_FORM},
        {.line = "drop cost", .reason = LAYOUTSHEET_FORM},
        {.line = "drop cost ", .reason = LAYOUTSHEET_FORM},
        {.line = "drop  range", .reason = LAYOUTSHEET_FORM},
        {.line = "drop cost range ", .reason = LAYOUTSHEET_FORM},
        {.line = "drop cost range week", .reason = LAYOUTSHEET_FORM},
        {.line = "drop cost range\nnote a", .reason = LAYOUTSHEET_FORM},
        {.line = "drop Cost range", .reason = LAYOUTSHEET_FORM},
        {.line = "drop cost a_name_of_twenty_five_xxx", .reason = LAYOUTSHEET_FORM},
        {.line = "dropped cost range", .reason = LAYOUTSHEET_LAYOUT, .layout = LAYOUT_WORD},
    };
    check_refused(test, start, lines, sizeof lines / sizeof lines[0]);
}

static bool closed_is(const char *sheet, const char *panel, const char *name) {
    const layoutsheet_setting *setting;
    if (layoutsheet_kit_read(sheet).reason != LAYOUTSHEET_OK) return false;
    setting = layoutsheet_closed(layoutsheet_kit_sheet());
    if (panel == NULL || setting == NULL) return panel == NULL && setting == NULL;
    return core_str_eq(setting->panel, core_str_from_cstr(panel)) && core_str_eq(setting->name, core_str_from_cstr(name));
}

static void t_the_first_setting_of_a_closed_panel(ctest_t *test) {
    CHECK(test, closed_is("layout tabs(runs)\nnote log", NULL, NULL));
    CHECK(test, closed_is("layout left(280:tabs(cost));tabs(runs,log)\nset cost colour red\nset log holds 1", NULL, NULL));
    CHECK(test, closed_is("layout tabs(runs,cost)\nset cost range week\nset log holds 1", "log", "holds"));
    CHECK(test, closed_is("layout tabs(runs)\nset cost colour red\nset cost range week\nset log holds 1", "cost", "colour"));
    CHECK(test, closed_is("layout tabs(runs,log)\nset log holds 1\nset log_2 holds 2", "log_2", "holds"));
    CHECK(test, closed_is("layout tabs(runs,log_2)\nset log holds 1\nset log_2 holds 2", "log", "holds"));
    CHECK(test, closed_is("layout tabs(runs,log,log_2)\nset log holds 1\nset log_2 holds 2", NULL, NULL));
}

static void t_a_refused_line_gives_its_reason_and_no_sheet(ctest_t *test) {
    static const bad_line lines[] = {
        {.line = "set old range week", .reason = LAYOUTSHEET_NO_PANEL},
        {.line = "set runs range week", .reason = LAYOUTSHEET_NO_NAME},
        {.line = "set cost range year", .reason = LAYOUTSHEET_NO_VALUE},
        {.line = "set cost range wee", .reason = LAYOUTSHEET_NO_VALUE},
        {.line = "set cost range 1", .reason = LAYOUTSHEET_NO_VALUE},
        {.line = "set cost unit 123", .reason = LAYOUTSHEET_NO_VALUE},
        {.line = "set cost unit 01", .reason = LAYOUTSHEET_NO_VALUE},
        {.line = "set cost unit 1a", .reason = LAYOUTSHEET_NO_VALUE},
        {.line = "set cost range", .reason = LAYOUTSHEET_FORM},
        {.line = "set cost range week\nnote a", .reason = LAYOUTSHEET_FORM},
        {.line = "add old", .reason = LAYOUTSHEET_NO_PANEL},
        {.line = "add runs", .reason = LAYOUTSHEET_LAYOUT, .layout = LAYOUT_THERE},
        {.line = "close cost", .reason = LAYOUTSHEET_LAYOUT, .layout = LAYOUT_UNKNOWN},
        {.line = "undo", .reason = LAYOUTSHEET_LAYOUT, .layout = LAYOUT_WORD},
        {.line = "note a", .reason = LAYOUTSHEET_LAYOUT, .layout = LAYOUT_WORD},
    };
    check_refused(test, start, lines, sizeof lines / sizeof lines[0]);
}

static void t_an_empty_line_only_checks_the_sheet(ctest_t *test) {
    CHECK_EQ_STR(test, layoutsheet_kit_after(start, ""), start);
    CHECK_EQ_STR(test, layoutsheet_kit_after("layout tabs(runs,old)\nset old size 3", ""), "layout tabs(runs)");
    CHECK_EQ_STR(test, layoutsheet_kit_sheet()->gone[0], "old");
    CHECK_EQ_I64(test, layoutsheet_kit_change("note a", "").reason, LAYOUTSHEET_NO_LAYOUT);
    CHECK_EQ_I64(test, layoutsheet_kit_change("layout tabs(old)", "").reason, LAYOUTSHEET_NOTHING_LEFT);
    CHECK_EQ_U64(test, layoutsheet_kit_sheet()->gone_count, 1);
}

CTEST_SUITE("layoutsheet_change", {"a_line_changes_the_layout", t_a_line_changes_the_layout},
            {"an_unknown_line_survives", t_an_unknown_line_survives},
            {"a_setting_is_put_in_its_place_or_replaced", t_a_setting_is_put_in_its_place_or_replaced},
            {"a_known_value_replaces_one_of_a_newer_program", t_a_known_value_replaces_one_of_a_newer_program},
            {"a_closed_panel_keeps_its_settings", t_a_closed_panel_keeps_its_settings},
            {"a_setting_is_taken_away", t_a_setting_is_taken_away},
            {"a_setting_the_table_does_not_know_is_taken_away", t_a_setting_the_table_does_not_know_is_taken_away},
            {"a_setting_that_is_not_there_is_refused", t_a_setting_that_is_not_there_is_refused},
            {"a_drop_line_out_of_form_is_refused", t_a_drop_line_out_of_form_is_refused},
            {"the_first_setting_of_a_closed_panel", t_the_first_setting_of_a_closed_panel},
            {"a_refused_line_gives_its_reason_and_no_sheet", t_a_refused_line_gives_its_reason_and_no_sheet},
            {"an_empty_line_only_checks_the_sheet", t_an_empty_line_only_checks_the_sheet})
