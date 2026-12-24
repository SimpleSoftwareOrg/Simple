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
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        layoutsheet_fault fault = layoutsheet_kit_change(start, lines[index].line);
        CHECK_EQ_I64(test, fault.reason, lines[index].reason);
        CHECK_EQ_I64(test, fault.layout, lines[index].layout);
        CHECK_EQ_STR(test, layoutsheet_kit_text(), "");
        CHECK_EQ_U64(test, layoutsheet_kit_sheet()->tree.panel_count, 0);
    }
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
            {"a_refused_line_gives_its_reason_and_no_sheet", t_a_refused_line_gives_its_reason_and_no_sheet},
            {"an_empty_line_only_checks_the_sheet", t_an_empty_line_only_checks_the_sheet})
