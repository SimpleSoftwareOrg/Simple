#include "lib/view/layoutsheet/tests/layoutsheet_kit.h"

enum { TEXT_BYTES = LAYOUTSHEET_KIT_SHEET + 1, COST_CHOICES = 2, RUN_DIGITS = 10, PANELS = 7 };

static const layoutsheet_choice cost_choices[COST_CHOICES] = {{.name = "range", .words = "day week month"},
                                                              {.name = "unit", .words = "money tokens", .digits = 2}};
static const layoutsheet_choice log_choices[] = {{.name = "holds", .digits = RUN_DIGITS}};

static const layoutsheet_panel panels[PANELS] = {
    {.name = "items"},
    {.name = "agents"},
    {.name = "log", .choices = log_choices, .choice_count = 1},
    {.name = "runs"},
    {.name = "alarms"},
    {.name = "cost", .choices = cost_choices, .choice_count = COST_CHOICES},
    {.name = "top_10"},
};

const layoutsheet_rules layoutsheet_kit_rules = {.panels = panels,
                                                 .panel_count = PANELS,
                                                 .layout_line_max = LAYOUTSHEET_KIT_LAYOUT_LINE,
                                                 .line_max = LAYOUTSHEET_KIT_LINE,
                                                 .sheet_max = LAYOUTSHEET_KIT_SHEET};

static layoutsheet g_sheet;
static char g_text[TEXT_BYTES];

const layoutsheet *layoutsheet_kit_sheet(void) {
    return &g_sheet;
}

const char *layoutsheet_kit_text(void) {
    return g_text;
}

layoutsheet_fault layoutsheet_kit_read(const char *text) {
    return layoutsheet_read(&g_sheet, &layoutsheet_kit_rules, core_str_from_cstr(text));
}

const char *layoutsheet_kit_again(const char *text) {
    core_buf_t again;
    if (!core_buf_init(&again, g_text, sizeof g_text)) return "no room";
    if (layoutsheet_kit_read(text).reason != LAYOUTSHEET_OK) return "not read";
    return layoutsheet_write(&g_sheet, &layoutsheet_kit_rules, &again).reason == LAYOUTSHEET_OK ? g_text : "not written";
}

layoutsheet_fault layoutsheet_kit_change(const char *text, const char *line) {
    layoutsheet_wish wish = {.sheet = core_str_from_cstr(text), .line = core_str_from_cstr(line)};
    core_buf_t after;
    if (!core_buf_init(&after, g_text, sizeof g_text)) return (layoutsheet_fault){.reason = LAYOUTSHEET_NO_ROOM};
    return layoutsheet_change(&g_sheet, &layoutsheet_kit_rules, &wish, &after);
}

const char *layoutsheet_kit_after(const char *text, const char *line) {
    return layoutsheet_kit_change(text, line).reason == LAYOUTSHEET_OK ? g_text : "refused";
}
