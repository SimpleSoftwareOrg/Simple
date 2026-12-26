#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/layoutsheet/tests/layoutsheet_kit.h"

enum { PANELS = LAYOUT_PANELS_MAX, SHEET_BYTES = LAYOUTSHEET_KIT_SHEET, FULL_LINE = LAYOUTSHEET_KIT_LINE, ROOM = SHEET_BYTES + 200 };

static const char bytes_640[] =
    "column(500:row(500:column(500:tiles(1:p00_xxxxxxxxxxxxxxxxxxxx,1:p01_xxxxxxxxxxxxxxx),500:tiles(1:p0"
    "2_xxxxxxxxxxxxxxxxxxxx,1:p03_xxxxxxxxxxxxxxxxxxxx)),500:column(500:tiles(1:p04_xxxxxxxxxxxxxxxxxxxx,"
    "1:p05_xxxxxxxxxxxxxxxxxxxx),500:tiles(1:p06_xxxxxxxxxxxxxxxxxxxx,1:p07_xxxxxxxxxxxxxxxxxxxx))),500:r"
    "ow(500:column(500:tiles(1:p08_xxxxxxxxxxxxxxxxxxxx,1:p09_xxxxxxxxxxxxxxxxxxxx),500:tiles(1:p10_xxxxx"
    "xxxxxxxxxxxxxxx,1:p11_xxxxxxxxxxxxxxxxxxxx)),500:column(500:tiles(1:p12_xxxxxxxxxxxxxxxxxxxx,1:p13_x"
    "xxxxxxxxxxxxxxxxxxx),500:tiles(1:p14_xxxxxxxxxxxxxxxxxxxx,1:p15_xxxxxxxxxxxxxxxxxxxx))));phone(p00_x"
    "xxxxxxxxxxxxxxxxxxx,p01_xxxxxxxxxxxxxxx)";

static const char first_name[] = "abc_xxxxxxxxxxxxxxxxxxxx";
static const char after_first_name[] =
    ",q01_xxxxxxxxxxxxx),1:tabs(q02_xxxxxxxxxxxxxxxxxxxx,q03_xxxxxxxxxxxxxxxxxxxx),1:tabs(q04_xxxxxxxxxxxxxxxxxxxx,"
    "q05_xxxxxxxxxxxxxxxxxxxx),1:tabs(q06_xxxxxxxxxxxxxxxxxxxx,q07_xxxxxxxxxxxxxxxxxxxx),1:tabs(q08_xxxxxxxxxxxxxxxxxxxx,"
    "q09_xxxxxxxxxxxxxxxxxxxx),1:tabs(q10_xxxxxxxxxxxxxxxxxxxx,q11_xxxxxxxxxxxxxxxxxxxx),1:tabs(q12_xxxxxxxxxxxxxxxxxxxx,"
    "q13_xxxxxxxxxxxxxxxxxxxx,q14_xxxxxxxxxxxxxxxxxxxx));phone(q01_xxxxxxxxxxxxx,q02_xxxxxxxxxxxxxxxxxxxx,"
    "q03_xxxxxxxxxxxxxxxxxxxx,q04_xxxxxxxxxxxxxxxxxxxx,q05_xxxxxxxxxxxxxxxxxxxx,q06_xxxxxxxxxxxxxxxxxxxx,"
    "q07_xxxxxxxxxxxxxxxxxxxx,q08_xxxxxxxxxxxxxxxxxxxx)";

static const layoutsheet_choice g_choices[] = {{.name = "a_name_of_twenty_four_xx", .digits = LAYOUTSHEET_VALUE_MAX},
                                               {.name = "b", .digits = 1}};
static layout g_tree;
static layoutsheet_panel g_panels[PANELS];
static layoutsheet_rules g_rules;
static layoutsheet g_sheet;
static char g_full[ROOM];
static char g_after[ROOM];
static core_buf_t g_text;

static void put(const char *words) {
    core_buf_put_str(&g_text, core_str_from_cstr(words));
}

static void put_full_setting(const char *panel) {
    size_t end = core_buf_len(&g_text) + 1 + FULL_LINE;
    put("\nset ");
    put(panel);
    put(" ");
    put(g_choices[0].name);
    put(" ");
    while (core_buf_len(&g_text) < end) put("9");
}

static bool make_the_fullest_sheet(void) {
    if (layout_read(&g_tree, core_str_from_cstr(bytes_640)) != LAYOUT_OK || !core_buf_init(&g_text, g_full, sizeof g_full)) return false;
    g_rules = (layoutsheet_rules){.panels = g_panels,
                                  .panel_count = PANELS,
                                  .layout_line_max = LAYOUTSHEET_KIT_LAYOUT_LINE,
                                  .line_max = FULL_LINE,
                                  .sheet_max = SHEET_BYTES};
    put("layout ");
    put(bytes_640);
    for (uint32_t panel = 0; panel < PANELS; panel++) {
        g_panels[panel] = (layoutsheet_panel){.name = g_tree.panels[panel].name, .choices = g_choices, .choice_count = 2};
        put_full_setting(g_panels[panel].name);
    }
    return true;
}

static layoutsheet_fault read_with(const layoutsheet_rules *rules) {
    return layoutsheet_read(&g_sheet, rules, core_buf_str(&g_text));
}

static layoutsheet_fault write_into(const layoutsheet_rules *rules, size_t room) {
    core_buf_t after;
    layoutsheet_fault fault;
    if (!core_buf_init(&after, g_after, room)) return (layoutsheet_fault){.reason = LAYOUTSHEET_FORM};
    core_buf_put_char(&after, '>');
    fault = layoutsheet_write(&g_sheet, rules, &after);
    if (fault.reason != LAYOUTSHEET_OK && strcmp(g_after, ">") != 0) fault.reason = LAYOUTSHEET_FORM;
    return fault;
}

static layoutsheet_fault change_full(const char *line) {
    layoutsheet_wish wish = {.sheet = core_buf_str(&g_text), .line = core_str_from_cstr(line)};
    core_buf_t after;
    if (!core_buf_init(&after, g_after, sizeof g_after)) return (layoutsheet_fault){.reason = LAYOUTSHEET_FORM};
    return layoutsheet_change(&g_sheet, &g_rules, &wish, &after);
}

static void t_the_fullest_sheet_goes_there_and_back(ctest_t *test) {
    CHECK(test, make_the_fullest_sheet());
    CHECK_EQ_U64(test, strcspn(g_full, "\n"), 647);
    CHECK_EQ_U64(test, strlen(g_full), 2199);
    CHECK_EQ_I64(test, read_with(&g_rules).reason, LAYOUTSHEET_OK);
    CHECK_EQ_U64(test, g_sheet.setting_count, LAYOUTSHEET_SETTINGS_MAX);
    CHECK(test, g_sheet.settings[LAYOUTSHEET_SETTINGS_MAX - 1].known);
    CHECK_EQ_I64(test, write_into(&g_rules, SHEET_BYTES + 2).reason, LAYOUTSHEET_OK);
    CHECK_EQ_STR(test, g_after + 1, g_full);
    CHECK_EQ_I64(test, write_into(&g_rules, SHEET_BYTES + 1).reason, LAYOUTSHEET_NO_ROOM);
}

static void t_one_byte_less_for_the_layout_line_is_refused(ctest_t *test) {
    layoutsheet_rules tight;
    CHECK(test, make_the_fullest_sheet());
    tight = g_rules;
    tight.layout_line_max--;
    CHECK_EQ_I64(test, read_with(&tight).reason, LAYOUTSHEET_LONG_LAYOUT);
    CHECK_EQ_U64(test, read_with(&tight).over, 1);
    CHECK_EQ_U64(test, g_sheet.tree.panel_count, 0);
    CHECK_EQ_I64(test, read_with(&g_rules).reason, LAYOUTSHEET_OK);
    CHECK_EQ_I64(test, write_into(&tight, ROOM).reason, LAYOUTSHEET_LONG_LAYOUT);
    CHECK_EQ_U64(test, write_into(&tight, ROOM).over, 1);
}

static void t_one_byte_less_for_the_sheet_is_refused(ctest_t *test) {
    layoutsheet_rules tight;
    CHECK(test, make_the_fullest_sheet());
    tight = g_rules;
    tight.sheet_max -= 3;
    CHECK_EQ_I64(test, read_with(&tight).reason, LAYOUTSHEET_LONG_SHEET);
    CHECK_EQ_U64(test, read_with(&tight).over, 3);
    CHECK_EQ_I64(test, read_with(&g_rules).reason, LAYOUTSHEET_OK);
    CHECK_EQ_I64(test, write_into(&tight, ROOM).reason, LAYOUTSHEET_LONG_SHEET);
    CHECK_EQ_U64(test, write_into(&tight, ROOM).over, 3);
    tight.sheet_max += 2;
    CHECK_EQ_U64(test, read_with(&tight).over, 1);
}

static void t_a_seventeenth_setting_is_refused(ctest_t *test) {
    CHECK(test, make_the_fullest_sheet());
    CHECK_EQ_I64(test, change_full("set p03_xxxxxxxxxxxxxxxxxxxx b 1").reason, LAYOUTSHEET_SETTINGS);
    CHECK_EQ_STR(test, g_after, "");
    CHECK_EQ_I64(test, change_full("set p03_xxxxxxxxxxxxxxxxxxxx a_name_of_twenty_four_xx 1").reason, LAYOUTSHEET_OK);
    CHECK_EQ_U64(test, strlen(g_after), 2199 - 41);
    g_rules.sheet_max += 200;
    put("\nset p15_xxxxxxxxxxxxxxxxxxxx b 1");
    CHECK_EQ_I64(test, read_with(&g_rules).reason, LAYOUTSHEET_SETTINGS);
}

static void t_a_dropped_setting_makes_room_for_the_17th(ctest_t *test) {
    CHECK(test, make_the_fullest_sheet());
    CHECK_EQ_I64(test, change_full("drop p03_xxxxxxxxxxxxxxxxxxxx a_name_of_twenty_four_xx").reason, LAYOUTSHEET_OK);
    CHECK_EQ_U64(test, g_sheet.setting_count, LAYOUTSHEET_SETTINGS_MAX - 1);
    CHECK_EQ_U64(test, strlen(g_after), 2199 - 97);
    CHECK(test, core_buf_init(&g_text, g_full, sizeof g_full));
    put(g_after);
    CHECK_EQ_I64(test, change_full("set p03_xxxxxxxxxxxxxxxxxxxx b 1").reason, LAYOUTSHEET_OK);
    CHECK_EQ_U64(test, g_sheet.setting_count, LAYOUTSHEET_SETTINGS_MAX);
    CHECK_EQ_U64(test, strlen(g_after), 2199 - 97 + 33);
}

static bool make_a_layout_with_a_panel_that_goes(uint32_t cut) {
    if (!core_buf_init(&g_text, g_full, sizeof g_full)) return false;
    put("layout row(993:tabs(o),1:tabs(");
    put(&first_name[cut]);
    put(after_first_name);
    if (layout_read(&g_tree, core_str_from_cstr(&g_full[strlen("layout ")])) != LAYOUT_OK) return false;
    for (uint32_t panel = 1; panel < PANELS; panel++) g_panels[panel - 1] = (layoutsheet_panel){.name = g_tree.panels[panel].name};
    g_rules.panel_count = PANELS - 1;
    return true;
}

static void t_a_layout_can_get_too_long_when_a_panel_goes(ctest_t *test) {
    CHECK(test, make_the_fullest_sheet());
    for (uint32_t cut = 0; cut < 2; cut++) {
        CHECK(test, make_a_layout_with_a_panel_that_goes(cut));
        CHECK_EQ_U64(test, strlen(g_full), LAYOUTSHEET_KIT_LAYOUT_LINE - cut);
        CHECK_EQ_I64(test, read_with(&g_rules).reason, LAYOUTSHEET_NOTHING_LEFT);
        CHECK_EQ_I64(test, read_with(&g_rules).layout, LAYOUT_LONG);
        CHECK_EQ_STR(test, g_sheet.gone[0], "o");
    }
    CHECK(test, make_a_layout_with_a_panel_that_goes(2));
    CHECK_EQ_I64(test, change_full("").reason, LAYOUTSHEET_OK);
    CHECK_EQ_U64(test, strlen(g_after), LAYOUTSHEET_KIT_LAYOUT_LINE);
}

static void t_a_change_that_makes_the_sheet_too_long_says_by_how_much(ctest_t *test) {
    layoutsheet_fault fault;
    CHECK(test, make_the_fullest_sheet());
    core_buf_truncate(&g_text, SHEET_BYTES - 41);
    g_rules.sheet_max = SHEET_BYTES - 41;
    CHECK_EQ_I64(test, change_full("").reason, LAYOUTSHEET_OK);
    fault = change_full("set p15_xxxxxxxxxxxxxxxxxxxx a_name_of_twenty_four_xx 12345678");
    CHECK_EQ_I64(test, fault.reason, LAYOUTSHEET_LONG_SHEET);
    CHECK_EQ_U64(test, fault.over, 7);
    CHECK_EQ_STR(test, g_after, "");
    CHECK_EQ_U64(test, g_sheet.setting_count, 0);
}

static void t_the_layout_line_has_a_limit_of_its_own(ctest_t *test) {
    static const char layout_97[] = "layout left(280:tabs(items,agents));bottom(-220:tabs(log,log_2));tabs(runs,alarms*);phone(alarms)";
    static const char set_97[] = "set p15_xxxxxxxxxxxxxxxxxxxx a_name_of_twenty_four_xx 1234567890123456789012345678901234567890123";
    static const char drop_97[] = "drop p15_xxxxxxxxxxxxxxxxxxxx a_name_of_twenty_four_xx 123456789012345678901234567890123456789012";
    layoutsheet_fault fault;
    CHECK_EQ_U64(test, strlen(layout_97), FULL_LINE + 1);
    CHECK_EQ_U64(test, strlen(set_97), FULL_LINE + 1);
    CHECK_EQ_U64(test, strlen(drop_97), FULL_LINE + 1);
    CHECK_EQ_STR(test, layoutsheet_kit_again(layout_97), layout_97);
    CHECK(test, make_the_fullest_sheet());
    CHECK_EQ_I64(test, change_full(set_97).reason, LAYOUTSHEET_LONG_LINE);
    CHECK_EQ_U64(test, change_full(set_97).over, 1);
    CHECK_EQ_I64(test, change_full(drop_97).reason, LAYOUTSHEET_LONG_LINE);
    CHECK_EQ_U64(test, change_full(drop_97).over, 1);
    core_buf_truncate(&g_text, LAYOUTSHEET_KIT_LAYOUT_LINE);
    put("\n");
    put(set_97);
    fault = read_with(&g_rules);
    CHECK_EQ_I64(test, fault.reason, LAYOUTSHEET_LONG_LINE);
    CHECK_EQ_U64(test, fault.over, 1);
}

CTEST_SUITE("layoutsheet_limits", {"the_fullest_sheet_goes_there_and_back", t_the_fullest_sheet_goes_there_and_back},
            {"one_byte_less_for_the_layout_line_is_refused", t_one_byte_less_for_the_layout_line_is_refused},
            {"one_byte_less_for_the_sheet_is_refused", t_one_byte_less_for_the_sheet_is_refused},
            {"a_seventeenth_setting_is_refused", t_a_seventeenth_setting_is_refused},
            {"a_dropped_setting_makes_room_for_the_17th", t_a_dropped_setting_makes_room_for_the_17th},
            {"a_layout_can_get_too_long_when_a_panel_goes", t_a_layout_can_get_too_long_when_a_panel_goes},
            {"a_change_that_makes_the_sheet_too_long_says_by_how_much", t_a_change_that_makes_the_sheet_too_long_says_by_how_much},
            {"the_layout_line_has_a_limit_of_its_own", t_the_layout_line_has_a_limit_of_its_own})
