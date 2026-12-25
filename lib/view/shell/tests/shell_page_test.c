#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/shell/tests/shell_kit.h"

enum { PAGE_PANELS_SHOWN = 2 };

typedef struct page_sentence {
    const char *words;
    shell_state states[6];
    uint32_t count;
    bool alarm;
    uint8_t entries_broken;
    uint8_t reserved[2];
} page_sentence;

static core_str_t page_str(const char *text) {
    return core_str_from_cstr(text);
}

static void t_well_is_said_only_when_all_is_known(ctest_t *test) {
    static const page_sentence rows[] = {
        {.words = "\"Not known yet\""},
        {.words = "\"Nothing is broken\"", .states = {SHELL_WELL, SHELL_WELL}, .count = 2},
        {.words = "\"1 without news\"", .states = {SHELL_WELL, SHELL_NO_NEWS}, .count = 2},
        {.words = "\"1 stuck\"", .states = {SHELL_STUCK, SHELL_WELL}, .count = 2},
        {.words = "\"2 broken, 1 stuck, 1 without news\"", .states = {SHELL_BROKEN, SHELL_STUCK, SHELL_WELL, SHELL_NO_NEWS, SHELL_BROKEN}, .count = 5},
        {.words = "\"1 broken\"", .states = {SHELL_WELL}, .count = 1, .alarm = true},
        {.words = "\"1 broken, nothing else is known\"", .alarm = true},
        {.words = "\"1 broken\"", .states = {SHELL_WELL}, .count = 1, .entries_broken = 1},
        {.words = "\"2 broken, 1 without news\"", .states = {SHELL_WELL, SHELL_NO_NEWS}, .count = 2, .entries_broken = 2, .alarm = true},
        {.words = "\"1 broken, 1 stuck\"", .states = {SHELL_BROKEN, SHELL_STUCK}, .count = 2, .entries_broken = 2},
        {.words = "\"2 broken, nothing else is known\"", .entries_broken = 2},
    };
    for (size_t row = 0; row < sizeof rows / sizeof *rows; row++) {
        shell_kit *kit = shell_kit_begin();
        for (uint32_t index = 0; index < rows[row].count; index++) kit->sources[index].state = rows[row].states[index];
        for (uint32_t index = 0; index < rows[row].entries_broken; index++) kit->entries[index + 1].broken = 3;
        kit->page.source_count = rows[row].count;
        if (rows[row].alarm) kit->page.alarm = page_str("The oven does not answer");
        CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
        CHECK_EQ_STR(test, shell_kit_data("/shell/well"), rows[row].words);
    }
}

static void t_the_emergency_line_is_in_no_layout(ctest_t *test) {
    static const char alarm[] = "[{\"words\":\"The oven does not answer, since 10:42\",\"stop\":[{\"words\":\"Stop all\"}]}]";
    shell_kit *kit = shell_kit_begin();
    kit->page.alarm = page_str("The oven does not answer");
    kit->page.since = page_str("10:42");
    kit->page.stop = page_str("Stop all");
    CHECK_EQ_I64(test, shell_kit_change("close ShellAlarm"), SHELL_REFUSED);
    CHECK_EQ_I64(test, shell_kit_change("move ShellAlarm bottom ."), SHELL_REFUSED);
    CHECK_EQ_I64(test, shell_kit_change("close cost"), SHELL_DONE);
    CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, shell_kit_data("/shell/alarm"), alarm);
    CHECK_EQ_STR(test, shell_kit_data("/dock/layout"), "\"tabs(runs)\"");
    CHECK_EQ_STR(test, shell_kit_prop("root", "children"), "[\"ShellAlarm\",\"ShellMiddle\",\"ShellFoot\"]");
    kit->page.phone = true;
    CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, shell_kit_data("/shell/alarm"), alarm);
    CHECK_EQ_STR(test, shell_kit_prop("root", "children"), "[\"ShellAlarm\",\"ShellWork\",\"ShellFoot\",\"ShellLow\"]");
}

static void page_fill(shell_kit *kit) {
    static const char *const names[] = {"e0", "e1", "e2", "e3", "e4", "e5", "e6", "e7", "e8", "e9", "e10"};
    for (uint32_t index = 0; index < SHELL_ENTRIES_MAX + SHELL_FOOT_MAX + 1; index++) {
        kit->entries[index] = (shell_entry){.name = names[index], .icon = "play", .label = page_str(names[index]), .count = 1, .broken = 1000, .warned = 2};
        kit->entries[index].place = index < SHELL_ENTRIES_MAX ? SHELL_ALL : SHELL_FOOT;
    }
    for (uint32_t index = 0; index < SHELL_FIGURES_MAX + 1; index++) kit->figures[index] = (shell_figure){.name = names[index], .words = page_str("7 open")};
    kit->page.entry_count = SHELL_ENTRIES_MAX + SHELL_FOOT_MAX;
    kit->page.figure_count = SHELL_FIGURES_MAX;
    kit->page.stop = page_str("Stop all");
}

static void t_the_frame_has_at_most_60_components(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    page_fill(kit);
    CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, shell_kit_surface()->comp_count, SHELL_KIT_OWN + 58 + PAGE_PANELS_SHOWN);
    CHECK_EQ_STR(test, shell_kit_prop("ShellTo_e0", "badge"), "\"! 999+\"");
    CHECK_EQ_STR(test, shell_kit_prop("ShellTo_e0", "@accessibility"), "{\"label\":\"e0, 999+ broken, 2 to look at, 1\"}");
    CHECK_EQ_STR(test, shell_kit_prop("ShellRailFoot", "children"), "[\"ShellTo_e8\",\"ShellTo_e9\"]");
    kit->page.phone = true;
    CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, shell_kit_surface()->comp_count, SHELL_KIT_OWN + 59 + PAGE_PANELS_SHOWN);
    CHECK_EQ_STR(test, shell_kit_prop("ShellBar", "children"), "[\"ShellTo_e0\",\"ShellTo_e1\",\"ShellTo_e2\",\"ShellTo_e3\"]");
    CHECK_EQ_STR(test, shell_kit_prop("ShellMore", "children"),
                 "[\"ShellMoreButton\",\"ShellTo_e4\",\"ShellTo_e5\",\"ShellTo_e6\",\"ShellTo_e7\",\"ShellTo_e8\",\"ShellTo_e9\"]");
    CHECK_EQ_STR(test, shell_kit_data("/shell/more"), "\"More, 6 broken\"");
    CHECK(test, shell_kit_surface()->comp_count - SHELL_KIT_OWN - PAGE_PANELS_SHOWN <= SHELL_COMPONENTS_MAX);
}

static void t_the_main_action_stands_on_every_page(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    for (uint32_t form = 0; form < 2; form++) {
        kit->page.phone = form == 1;
        CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
        CHECK_EQ_STR(test, shell_kit_data("/shell/main"), "\"New run\"");
        CHECK_EQ_STR(test, shell_kit_prop("ShellMain", "variant"), "\"primary\"");
        CHECK_EQ_STR(test, shell_kit_prop("ShellHead", "children"), "[\"ShellBefore\",\"ShellScreens\",\"ShellAfter\",\"ShellFind\",\"ShellMain\"]");
    }
}

static void t_a_line_without_words_is_an_empty_list(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, shell_kit_data("/shell/news"), "[]");
    CHECK_EQ_STR(test, shell_kit_data("/shell/alarm"), "[]");
    CHECK_EQ_STR(test, shell_kit_data("/shell/stop"), "[]");
    kit->page.news = page_str("New for you: the cost\nof a run");
    CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, shell_kit_sent(), "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"wall\",\"path\":\"/shell/news\","
                                         "\"value\":[{\"words\":\"New for you: the cost of a run\"}]}}\n");
}

static void t_figures_keep_the_order_of_the_app(ctest_t *test) {
    shell_kit *kit = shell_kit_begin();
    kit->figures[0] = (shell_figure){.name = "runs", .words = page_str("2 runs")};
    kit->figures[1] = (shell_figure){.name = "cost", .words = page_str("4.80 today")};
    kit->page.figure_count = 2;
    CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, shell_kit_data("/shell/figures"), "[{\"words\":\"2 runs\",\"name\":\"runs\"},{\"words\":\"4.80 today\",\"name\":\"cost\"}]");
}

static void page_break_a_name(shell_kit *kit, uint32_t fault) {
    if (fault == 0) kit->entries[1].name = "e0";
    if (fault == 1) kit->entries[1].name = "E1";
    if (fault == 2) kit->entries[1].icon = NULL;
    if (fault == 3) kit->figures[1].name = "a b";
}

static void page_break_a_number(shell_kit *kit, uint32_t fault) {
    if (fault == 4) kit->page.entry_count++;
    if (fault == 5) kit->page.figure_count++;
    if (fault == 6) kit->page.source_count = SHELL_SOURCES_MAX + 1;
    if (fault == 7) kit->page.main = page_str("");
    if (fault == 8) kit->entries[8].place = SHELL_ALL;
}

static void t_a_page_that_is_wrong_is_not_drawn(ctest_t *test) {
    for (uint32_t fault = 0; fault < 9; fault++) {
        shell_kit *kit = shell_kit_begin();
        page_fill(kit);
        page_break_a_name(kit, fault);
        page_break_a_number(kit, fault);
        CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_BAD_ARG);
    }
}

static void t_undo_says_what_was_undone(ctest_t *test) {
    static const char *const rows[][2] = {
        {"close cost", "Undone: closing Cost"},       {"add alarms", "Undone: adding Alarms"},     {"move cost left runs", "Undone: moving Cost"},
        {"tiles cost", "Undone: the form of Cost"},   {"side left 320", "Undone: a side"},         {"phone cost 0", "Undone: the place on the phone of Cost"},
        {"standard", "Undone: the standard"},
    };
    for (size_t row = 0; row < sizeof rows / sizeof *rows; row++) {
        char expected[96] = "[{\"words\":\"";
        shell_kit *kit = shell_kit_begin();
        kit->standards[0].layout = page_str("left(280:tabs(gone));tabs(runs,cost)");
        CHECK(test, shell_kit_follow());
        CHECK_EQ_I64(test, shell_kit_change(rows[row][0]), SHELL_DONE);
        CHECK_EQ_I64(test, shell_kit_change("undo"), SHELL_DONE);
        CHECK_EQ_I64(test, shell_kit_show(), A2UI_VIEW_OK);
        memcpy(expected + strlen(expected), rows[row][1], strlen(rows[row][1]) + 1);
        memcpy(expected + strlen(expected), "\"}]", sizeof "\"}]");
        CHECK_EQ_STR(test, shell_kit_data("/shell/said"), expected);
    }
}

CTEST_SUITE("shell_page",
            {"well_is_said_only_when_all_is_known", t_well_is_said_only_when_all_is_known},
            {"the_emergency_line_is_in_no_layout", t_the_emergency_line_is_in_no_layout},
            {"the_frame_has_at_most_60_components", t_the_frame_has_at_most_60_components},
            {"the_main_action_stands_on_every_page", t_the_main_action_stands_on_every_page},
            {"a_line_without_words_is_an_empty_list", t_a_line_without_words_is_an_empty_list},
            {"figures_keep_the_order_of_the_app", t_figures_keep_the_order_of_the_app},
            {"a_page_that_is_wrong_is_not_drawn", t_a_page_that_is_wrong_is_not_drawn},
            {"undo_says_what_was_undone", t_undo_says_what_was_undone})
