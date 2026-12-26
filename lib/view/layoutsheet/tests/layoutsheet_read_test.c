#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/layoutsheet/tests/layoutsheet_kit.h"

typedef struct bad_sheet {
    const char *text;
    layoutsheet_reason reason;
    layout_rc layout;
} bad_sheet;

static const char full[] =
    "layout left(280:tabs(items,agents));bottom(-220:tabs(log,log_2));tabs(runs,alarms*)\n"
    "set cost range week\nset log_2 holds 208";

static bool is_word(core_str_t word, const char *wanted) {
    return core_str_eq(word, core_str_from_cstr(wanted));
}

static void check_bad(ctest_t *test, const bad_sheet *sheets, size_t count) {
    for (size_t index = 0; index < count; index++) {
        layoutsheet_fault fault = layoutsheet_kit_read(sheets[index].text);
        CHECK_EQ_I64(test, fault.reason, sheets[index].reason);
        CHECK_EQ_I64(test, fault.layout, sheets[index].layout);
        CHECK_EQ_U64(test, layoutsheet_kit_sheet()->tree.panel_count, 0);
        CHECK_EQ_U64(test, layoutsheet_kit_sheet()->setting_count, 0);
        CHECK_EQ_U64(test, layoutsheet_kit_sheet()->others.len, 0);
    }
}

static void t_layout_and_settings_are_read(ctest_t *test) {
    const layoutsheet *sheet = layoutsheet_kit_sheet();
    CHECK_EQ_I64(test, layoutsheet_kit_read(full).reason, LAYOUTSHEET_OK);
    CHECK_EQ_U64(test, sheet->tree.panel_count, 6);
    CHECK_EQ_STR(test, sheet->tree.panels[3].name, "log_2");
    CHECK_EQ_U64(test, sheet->setting_count, 2);
    CHECK(test, is_word(sheet->settings[0].panel, "cost"));
    CHECK(test, is_word(sheet->settings[0].name, "range"));
    CHECK(test, is_word(sheet->settings[0].value, "week"));
    CHECK(test, is_word(sheet->settings[1].panel, "log_2"));
    CHECK(test, is_word(sheet->settings[1].name, "holds"));
    CHECK(test, is_word(sheet->settings[1].value, "208"));
    CHECK(test, sheet->settings[0].known && sheet->settings[1].known);
    CHECK_EQ_U64(test, sheet->others.len, 0);
    CHECK_EQ_U64(test, sheet->gone_count, 0);
    CHECK_EQ_STR(test, layoutsheet_kit_again(full), full);
}

static void t_the_layout_line_stands_first_and_once(ctest_t *test) {
    static const bad_sheet sheets[] = {
        {.text = "", .reason = LAYOUTSHEET_NO_LAYOUT},
        {.text = NULL, .reason = LAYOUTSHEET_NO_LAYOUT},
        {.text = "set cost range week", .reason = LAYOUTSHEET_NO_LAYOUT},
        {.text = "layouts tabs(runs)", .reason = LAYOUTSHEET_NO_LAYOUT},
        {.text = "layout tabs(runs)\nlayout tabs(runs)", .reason = LAYOUTSHEET_TWO_LAYOUTS},
        {.text = "layout tabs(runs)\nset cost range week\nnote a\nlayout", .reason = LAYOUTSHEET_TWO_LAYOUTS},
        {.text = "set cost range week\nlayout tabs(runs)", .reason = LAYOUTSHEET_LATE_LAYOUT},
        {.text = "\nlayout tabs(runs)", .reason = LAYOUTSHEET_LATE_LAYOUT},
    };
    check_bad(test, sheets, sizeof sheets / sizeof sheets[0]);
}

static void t_a_bad_layout_has_the_reason_of_the_layout(ctest_t *test) {
    static const bad_sheet sheets[] = {
        {.text = "layout", .reason = LAYOUTSHEET_LAYOUT, .layout = LAYOUT_WORD},
        {.text = "layout tabs()", .reason = LAYOUTSHEET_LAYOUT, .layout = LAYOUT_EMPTY},
        {.text = "layout tabs(runs,runs)", .reason = LAYOUTSHEET_LAYOUT, .layout = LAYOUT_TWICE},
        {.text = "layout tabs(runs) ", .reason = LAYOUTSHEET_LAYOUT, .layout = LAYOUT_END},
    };
    check_bad(test, sheets, sizeof sheets / sizeof sheets[0]);
}

static void t_a_line_out_of_form_is_refused(ctest_t *test) {
    static const bad_sheet sheets[] = {
        {.text = "layout tabs(runs)\n", .reason = LAYOUTSHEET_FORM},
        {.text = "layout tabs(runs)\n\nnote a", .reason = LAYOUTSHEET_FORM},
        {.text = "layout tabs(runs)\nnote\ta", .reason = LAYOUTSHEET_FORM},
        {.text = "layout tabs(runs)\nnote a\x7f", .reason = LAYOUTSHEET_FORM},
        {.text = "layout tabs(runs)\nset", .reason = LAYOUTSHEET_FORM},
        {.text = "layout tabs(runs)\nset cost", .reason = LAYOUTSHEET_FORM},
        {.text = "layout tabs(runs)\nset cost range", .reason = LAYOUTSHEET_FORM},
        {.text = "layout tabs(runs)\nset cost range ", .reason = LAYOUTSHEET_FORM},
        {.text = "layout tabs(runs)\nset cost range week ", .reason = LAYOUTSHEET_FORM},
        {.text = "layout tabs(runs)\nset cost range w/k", .reason = LAYOUTSHEET_FORM},
        {.text = "layout tabs(runs)\nset 1cost range week", .reason = LAYOUTSHEET_FORM},
        {.text = "layout tabs(runs)\nset cost Range week", .reason = LAYOUTSHEET_FORM},
        {.text = "layout tabs(runs)\nset cost a_name_of_twenty_five_xxx week", .reason = LAYOUTSHEET_FORM},
        {.text = "layout tabs(runs)\nset cost new 1234567890123456789012345678901234567890123456789", .reason = LAYOUTSHEET_FORM},
    };
    check_bad(test, sheets, sizeof sheets / sizeof sheets[0]);
}

static void t_settings_are_sorted_and_stand_once(ctest_t *test) {
    static const bad_sheet sheets[] = {
        {.text = "layout tabs(runs)\nset log holds 1\nset cost range week", .reason = LAYOUTSHEET_ORDER},
        {.text = "layout tabs(runs)\nset cost unit 1\nset cost range week", .reason = LAYOUTSHEET_ORDER},
        {.text = "layout tabs(runs)\nset log_2 holds 1\nset log holds 1", .reason = LAYOUTSHEET_ORDER},
        {.text = "layout tabs(runs)\nset old range 1\nset cost range week", .reason = LAYOUTSHEET_ORDER},
        {.text = "layout tabs(runs)\nnote a\nset cost range week", .reason = LAYOUTSHEET_ORDER},
        {.text = "layout tabs(runs)\nset cost range day\nset cost range week", .reason = LAYOUTSHEET_TWICE},
        {.text = "layout tabs(runs)\nset cost range day\nset cost range year", .reason = LAYOUTSHEET_TWICE},
    };
    check_bad(test, sheets, sizeof sheets / sizeof sheets[0]);
}

static void t_a_setting_of_a_newer_program_is_marked_and_kept(ctest_t *test) {
    static const char text[] = "layout tabs(runs)\nset cost colour red\nset cost range year\nset cost unit 100\nset runs age 3";
    const layoutsheet *sheet = layoutsheet_kit_sheet();
    CHECK_EQ_STR(test, layoutsheet_kit_again(text), text);
    CHECK_EQ_U64(test, sheet->setting_count, 4);
    for (uint32_t index = 0; index < sheet->setting_count; index++) CHECK(test, !sheet->settings[index].known);
    CHECK_EQ_U64(test, sheet->gone_count, 0);
}

static void t_a_value_has_every_kind_of_sign(ctest_t *test) {
    static const char text[] =
        "layout tabs(runs)\nset cost a ABCDEFGHIJKLMNOPQRSTUVWXYZ\nset cost b abcdefghijklmnopqrstuvwxyz\nset cost c 0123456789\n"
        "set cost d .\nset cost e _\nset cost f -";
    CHECK_EQ_STR(test, layoutsheet_kit_again(text), text);
    CHECK_EQ_U64(test, layoutsheet_kit_sheet()->setting_count, 6);
    CHECK(test, is_word(layoutsheet_kit_sheet()->settings[3].value, "."));
}

static void t_a_value_of_0_is_a_number(ctest_t *test) {
    static const char text[] = "layout tabs(runs)\nset cost unit 0\nset log holds 00";
    CHECK_EQ_STR(test, layoutsheet_kit_again(text), text);
    CHECK(test, layoutsheet_kit_sheet()->settings[0].known);
    CHECK(test, !layoutsheet_kit_sheet()->settings[1].known);
}

static void t_a_drop_line_in_a_sheet_is_an_unknown_line(ctest_t *test) {
    static const char text[] = "layout tabs(runs)\nset cost range week\ndrop cost range\ndrop";
    CHECK_EQ_STR(test, layoutsheet_kit_again(text), text);
    CHECK_EQ_U64(test, layoutsheet_kit_sheet()->setting_count, 1);
    CHECK(test, is_word(layoutsheet_kit_sheet()->others, "drop cost range\ndrop"));
    CHECK_EQ_I64(test, layoutsheet_kit_read("layout tabs(runs)\ndrop cost range\nset cost range week").reason, LAYOUTSHEET_ORDER);
}

static void t_lines_it_does_not_know_are_given_and_kept(ctest_t *test) {
    static const char text[] = "layout tabs(runs)\nset cost range week\nzoom 2\nnote  b \xc3\xa9\nnote a\nnote a\nsettings x";
    CHECK_EQ_STR(test, layoutsheet_kit_again(text), text);
    CHECK(test, is_word(layoutsheet_kit_sheet()->others, "zoom 2\nnote  b \xc3\xa9\nnote a\nnote a\nsettings x"));
}

static void t_a_panel_that_is_gone_is_taken_out_and_named(ctest_t *test) {
    static const char text[] =
        "layout left(200:tabs(old));row(400:tabs(runs,older),600:tabs(old_2));phone(old,runs)\n"
        "set cost range week\nset old size 3\nset oldest size 3\nset oldest unit 3\nnote old";
    const layoutsheet *sheet = layoutsheet_kit_sheet();
    CHECK_EQ_STR(test, layoutsheet_kit_again(text), "layout tabs(runs);phone(runs)\nset cost range week\nnote old");
    CHECK_EQ_U64(test, sheet->gone_count, 4);
    CHECK_EQ_STR(test, sheet->gone[0], "old");
    CHECK_EQ_STR(test, sheet->gone[1], "older");
    CHECK_EQ_STR(test, sheet->gone[2], "old_2");
    CHECK_EQ_STR(test, sheet->gone[3], "oldest");
}

static void t_nothing_is_left_when_all_panels_of_the_centre_are_gone(ctest_t *test) {
    static const char text[] = "layout left(200:tabs(runs));tabs(old,older)\nset cost range week\nset oldest size 3";
    const layoutsheet *sheet = layoutsheet_kit_sheet();
    layoutsheet_fault fault = layoutsheet_kit_read(text);
    CHECK_EQ_I64(test, fault.reason, LAYOUTSHEET_NOTHING_LEFT);
    CHECK_EQ_I64(test, fault.layout, LAYOUT_LAST);
    CHECK_EQ_U64(test, sheet->tree.panel_count, 0);
    CHECK_EQ_U64(test, sheet->setting_count, 0);
    CHECK_EQ_U64(test, sheet->gone_count, 3);
    CHECK_EQ_STR(test, sheet->gone[2], "oldest");
}

static void t_a_copy_exists_as_long_as_its_panel(ctest_t *test) {
    static const char *const there[] = {"log", "log_2", "log_9", "log_10", "log_99", "top_10", "top_10_2"};
    static const char *const gone[] = {"log_0", "log_1", "log_02", "log_100", "log_", "log2", "log_2_2", "old_2",
                                       "top_9", "top",   "lo",     "logs",    "logs2"};
    char text[64];
    for (size_t index = 0; index < sizeof there / sizeof there[0] + sizeof gone / sizeof gone[0]; index++) {
        bool exists = index < sizeof there / sizeof there[0];
        const char *name = exists ? there[index] : gone[index - sizeof there / sizeof there[0]];
        core_buf_t words;
        CHECK(test, core_buf_init(&words, text, sizeof text));
        core_buf_put_str(&words, core_str_from_cstr("layout tabs(runs,"));
        core_buf_put_str(&words, core_str_from_cstr(name));
        core_buf_put_str(&words, core_str_from_cstr(")"));
        CHECK_EQ_I64(test, layoutsheet_kit_read(text).reason, LAYOUTSHEET_OK);
        CHECK_EQ_U64(test, layoutsheet_kit_sheet()->gone_count, exists ? 0 : 1);
        CHECK_EQ_STR(test, exists ? name : layoutsheet_kit_sheet()->gone[0], name);
    }
}

static void t_an_empty_tree_is_not_written(ctest_t *test) {
    static layoutsheet sheet;
    char bytes[8];
    core_buf_t text;
    CHECK(test, core_buf_init(&text, bytes, sizeof bytes));
    CHECK_EQ_I64(test, layoutsheet_write(&sheet, &layoutsheet_kit_rules, &text).reason, LAYOUTSHEET_NO_LAYOUT);
    CHECK_EQ_U64(test, core_buf_len(&text), 0);
}

CTEST_SUITE("layoutsheet_read", {"layout_and_settings_are_read", t_layout_and_settings_are_read},
            {"the_layout_line_stands_first_and_once", t_the_layout_line_stands_first_and_once},
            {"a_bad_layout_has_the_reason_of_the_layout", t_a_bad_layout_has_the_reason_of_the_layout},
            {"a_line_out_of_form_is_refused", t_a_line_out_of_form_is_refused},
            {"settings_are_sorted_and_stand_once", t_settings_are_sorted_and_stand_once},
            {"a_setting_of_a_newer_program_is_marked_and_kept", t_a_setting_of_a_newer_program_is_marked_and_kept},
            {"a_value_has_every_kind_of_sign", t_a_value_has_every_kind_of_sign},
            {"a_value_of_0_is_a_number", t_a_value_of_0_is_a_number},
            {"a_drop_line_in_a_sheet_is_an_unknown_line", t_a_drop_line_in_a_sheet_is_an_unknown_line},
            {"lines_it_does_not_know_are_given_and_kept", t_lines_it_does_not_know_are_given_and_kept},
            {"a_panel_that_is_gone_is_taken_out_and_named", t_a_panel_that_is_gone_is_taken_out_and_named},
            {"nothing_is_left_when_all_panels_of_the_centre_are_gone", t_nothing_is_left_when_all_panels_of_the_centre_are_gone},
            {"a_copy_exists_as_long_as_its_panel", t_a_copy_exists_as_long_as_its_panel},
            {"an_empty_tree_is_not_written", t_an_empty_tree_is_not_written})
