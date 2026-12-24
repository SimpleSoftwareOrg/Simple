#include "ctest/ctest.h"
#include "lib/view/findlist/tests/findlist_kit.h"

enum { BEFORE_USED = 10 };

static core_str_t before_used[BEFORE_USED];

static findlist_lists before_lists(const char *const *used, uint32_t count) {
    findlist_lists lists = findlist_kit_lists(&findlist_kit_lead);
    for (uint32_t index = 0; index < count; index++) before_used[index] = findlist_kit_text(used[index]);
    lists.used = before_used;
    lists.used_count = count;
    return lists;
}

static void t_the_last_six_then_the_closed_panels(ctest_t *test) {
    static const char *const used[] = {"do stop_run", "go machines", "panel cost", "do night", "go till", "do new_request", "do pause_line"};
    findlist_lists lists = before_lists(used, 7);
    CHECK(test, findlist_kit_find(&lists, ""));
    CHECK_EQ_STR(test, findlist_kit_titles(6), "Stop a run, Machines, Cost, Nachtschicht starten, Каса, New request");
    CHECK_EQ_STR(test, findlist_kit_titles(60),
                 "Stop a run, Machines, Cost, Nachtschicht starten, Каса, New request, Alarms, Release notes, Машини, Größen");
    for (uint32_t index = 0; index < findlist_kit_rows.count; index++) {
        CHECK_EQ_U64(test, findlist_kit_rows.rows[index].group, index < 6 ? FINDLIST_LAST : FINDLIST_PANELS);
    }
    CHECK_EQ_U64(test, findlist_kit_rows.rows[0].source, FINDLIST_DO);
    CHECK_EQ_U64(test, findlist_kit_rows.rows[2].source, FINDLIST_PANELS);
}

static void t_nothing_stands_there_twice(ctest_t *test) {
    static const char *const used[] = {"panel alarms", "do night", "panel alarms", "do night", "panel sizes"};
    findlist_lists lists = before_lists(used, 5);
    CHECK(test, findlist_kit_find(&lists, ""));
    CHECK_EQ_STR(test, findlist_kit_titles(60), "Alarms, Nachtschicht starten, Größen, Release notes, Машини");
}

static void t_what_is_gone_gives_its_place_to_the_next(ctest_t *test) {
    static const char *const used[] = {"do old_action", "go old_screen", "rubbish",  "",        "found request214",
                                       "do night",      "go till",       "go cologne", "do check_day", "panel runs"};
    findlist_lists lists = before_lists(used, BEFORE_USED);
    CHECK(test, findlist_kit_find(&lists, ""));
    CHECK_EQ_STR(test, findlist_kit_titles(5), "Nachtschicht starten, Каса, Übersicht Köln, Abschluss prüfen, Runs");
    lists.found = findlist_kit_hits();
    CHECK(test, findlist_kit_find(&lists, ""));
    CHECK_EQ_STR(test, findlist_kit_titles(2), "Request 214, Nachtschicht starten");
}

static void t_finds_wait_for_the_first_letter(ctest_t *test) {
    findlist_lists lists = before_lists(NULL, 0);
    lists.found = findlist_kit_hits();
    static const char *const typed[] = {"", "   ", " -!? ", "\xCC\x88"};
    for (uint32_t index = 0; index < sizeof typed / sizeof typed[0]; index++) {
        CHECK(test, findlist_kit_find(&lists, typed[index]));
        CHECK_EQ_STR(test, findlist_kit_titles(60), "Alarms, Release notes, Машини, Größen");
    }
    CHECK(test, findlist_kit_find(&lists, "x"));
    CHECK_EQ_STR(test, findlist_kit_titles(60), "Request 214, Request 187");
}

CTEST_SUITE("findlist_before", {"the_last_six_then_the_closed_panels", t_the_last_six_then_the_closed_panels},
            {"nothing_stands_there_twice", t_nothing_stands_there_twice},
            {"what_is_gone_gives_its_place_to_the_next", t_what_is_gone_gives_its_place_to_the_next},
            {"finds_wait_for_the_first_letter", t_finds_wait_for_the_first_letter})
