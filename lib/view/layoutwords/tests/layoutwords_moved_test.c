#include "ctest/ctest.h"
#include "lib/view/layoutwords/tests/layoutwords_kit.h"

typedef struct moved_case {
    const char *layout;
    const char *lines;
    const char *moved;
    const char *note;
    const char *after;
} moved_case;

static const char nothing_moved[] = "Changed by an agent: sizes, sides or open tabs";

static void check(ctest_t *test, const moved_case *one) {
    CHECK_EQ_I64(test, layoutwords_kit_begin(one->layout), LAYOUT_OK);
    CHECK_EQ_I64(test, layoutwords_kit_ask(one->lines), LAYOUTWORDS_CHANGED);
    CHECK_EQ_STR(test, layoutwords_kit_moved(), one->moved);
    CHECK_EQ_STR(test, layoutwords_kit_note(), one->note);
    CHECK_EQ_STR(test, layoutwords_kit_text(), one->after);
}

static void t_every_moved_panel_is_named(ctest_t *test) {
    static const moved_case cases[] = {
        {layoutwords_kit_layout, "add cost;add queue;move runs into machines 0;close log", "cost queue runs log",
         "Changed by an agent: Cost in the middle, Queue in the middle, Runs in the middle and 1 more",
         "row(600:tabs(alarms,cost,queue*),400:tabs(runs,machines))"},
        {layoutwords_kit_layout, "move alarms left log", "alarms", "Changed by an agent: Alarms in the middle",
         "left(280:tabs(runs));row(300:tabs(alarms),300:tabs(log),400:tabs(machines))"},
        {layoutwords_kit_layout, "tiles alarms", "alarms log", "Changed by an agent: Alarms in the middle, Log in the middle",
         "left(280:tabs(runs));row(600:tiles(1:alarms,1:log),400:tabs(machines))"},
        {layoutwords_kit_layout, "move log side right;move log into alarms 1", "log", "Changed by an agent: Log in the middle",
         "left(280:tabs(runs));row(600:tabs(alarms,log*),400:tabs(machines))"},
        {layoutwords_kit_layout, "close log;move alarms into alarms 0", "log", "Changed by an agent: Log closed",
         "left(280:tabs(runs));row(600:tabs(alarms),400:tabs(machines))"},
        {layoutwords_kit_layout, "close log;add log side left", "log", "Changed by an agent: Log at the left",
         "left(280:tabs(runs,log*));row(600:tabs(alarms),400:tabs(machines))"},
        {layoutwords_kit_layout, "tiles alarms;tabs log;side left fold", "alarms log",
         "Changed by an agent: Alarms in the middle, Log in the middle", "left(-280:tabs(runs));row(600:tabs(alarms,log),400:tabs(machines))"},
        {"left(280:tabs(log));tiles(1:runs,2:cost)", "tile runs 2;tile runs 1;side left fold", "runs",
         "Changed by an agent: Runs in the middle", "left(-280:tabs(log));tiles(1:runs,2:cost)"},
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) check(test, &cases[index]);
}

static void t_the_area_is_the_one_a_panel_stands_in(ctest_t *test) {
    static const moved_case cases[] = {
        {layoutwords_kit_layout, "move machines side right;move log side bottom", "machines log",
         "Changed by an agent: Machines at the right, Log at the bottom",
         "left(280:tabs(runs));right(320:tabs(machines));bottom(220:tabs(log));tabs(alarms)"},
        {"bottom(220:row(500:tabs(runs),500:tabs(log)));tabs(alarms)", "add cost into log 0;close runs", "cost runs",
         "Changed by an agent: Cost at the bottom, Runs closed", "bottom(220:tabs(cost,log));tabs(alarms)"},
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) check(test, &cases[index]);
    CHECK_EQ_U64(test, layoutwords_kit_result()->moved[0].area, LAYOUT_SIDE_BOTTOM);
    CHECK_EQ_U64(test, layoutwords_kit_result()->moved[1].area, LAYOUT_SIDE_BOTTOM);
    CHECK_EQ_U64(test, layoutwords_kit_result()->moved[1].what, LAYOUTWORDS_CLOSED);
}

static void t_sizes_and_sides_move_nobody(ctest_t *test) {
    static const moved_case cases[] = {
        {layoutwords_kit_layout, "share 1 700", "", nothing_moved, "left(280:tabs(runs));row(700:tabs(alarms,log),300:tabs(machines))"},
        {layoutwords_kit_layout, "side left fold", "", nothing_moved, "left(-280:tabs(runs));row(600:tabs(alarms,log),400:tabs(machines))"},
        {layoutwords_kit_layout, "open log", "", nothing_moved, "left(280:tabs(runs));row(600:tabs(alarms,log*),400:tabs(machines))"},
        {"left(280:tabs(runs));tabs(left,cost)", "side left fold", "", nothing_moved, "left(-280:tabs(runs));tabs(left,cost)"},
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) check(test, &cases[index]);
}

static void t_a_tile_and_the_phone(ctest_t *test) {
    static const char tiles[] = "tiles(1:runs,2:cost);phone(cost,runs)";
    static const moved_case cases[] = {
        {tiles, "tile runs 2", "runs", "Changed by an agent: Runs in the middle", "tiles(2:runs,2:cost);phone(cost,runs)"},
        {tiles, "phone runs 0", "runs", "Changed by an agent: Runs in the middle", "tiles(1:runs,2:cost);phone(runs,cost)"},
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) check(test, &cases[index]);
}

CTEST_SUITE("layoutwords_moved",
            {"every_moved_panel_is_named", t_every_moved_panel_is_named},
            {"the_area_is_the_one_a_panel_stands_in", t_the_area_is_the_one_a_panel_stands_in},
            {"sizes_and_sides_move_nobody", t_sizes_and_sides_move_nobody},
            {"a_tile_and_the_phone", t_a_tile_and_the_phone})
