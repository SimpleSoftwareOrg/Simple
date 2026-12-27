#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/may/tests/may_kit.h"

enum { VIEWER_ROWS = 6, VIEWER_NAMED = 5, VIEWER_CHANGE = 1 };

static const may_need viewer_rows[VIEWER_ROWS] = {
    {.action = "garden.look", .kind = MAY_BASIC},
    {.action = "garden.other", .kind = MAY_BASIC},
    {.action = "garden.plant", .kind = MAY_BASIC, .writes = 1},
    {.action = "garden.own", .kind = MAY_OWN},
    {.action = "garden.owner", .kind = MAY_OWNER},
    {.action = "garden.see", .kind = MAY_AREA, .rule = MAY_ALL, .term = {{1, 1, 0}}},
};

static const char *const viewer_named[VIEWER_NAMED] = {"garden.look", "garden.plant", "garden.own", "garden.owner", "garden.see"};

static may_needs viewer_needs(size_t named) {
    may_needs needs = *may_kit_needs(viewer_rows, VIEWER_ROWS, KIT_ALL_ARMED);
    needs.viewer = viewer_named;
    needs.viewer_count = named;
    return needs;
}

static may_asking viewer_asks(uint8_t door) {
    may_asking asking = may_kit_asks(NULL, door);
    asking.caller = MAY_CALLER_VIEWER;
    return asking;
}

static bool viewer_may(const may_needs *needs, const may_asking *asking, const char *action) {
    may_verdict verdict = may_decide(needs, asking, core_str_from_cstr(action));
    return verdict.allowed && !verdict.hold;
}

static void t_the_viewer_sees_only_what_is_named(ctest_t *test) {
    may_needs needs = viewer_needs(1);
    may_asking asking = viewer_asks(MAY_DOOR_PAGE);
    CHECK(test, viewer_may(&needs, &asking, "garden.look"));
    CHECK(test, !viewer_may(&needs, &asking, "garden.other"));
    CHECK_EQ_STR(test, may_decide(&needs, &asking, core_str_from_cstr("garden.other")).text, "Not for this login.");
    needs.viewer = NULL;
    CHECK(test, !viewer_may(&needs, &asking, "garden.look"));
}

static void t_a_name_opens_a_look_of_any_kind_and_never_a_change(ctest_t *test) {
    may_needs needs = viewer_needs(VIEWER_NAMED);
    may_asking asking = viewer_asks(MAY_DOOR_PAGE);
    for (size_t index = 0; index < VIEWER_NAMED; index++) CHECK_EQ_U64(test, viewer_may(&needs, &asking, viewer_named[index]), index != VIEWER_CHANGE);
    CHECK(test, !viewer_may(&needs, &asking, "garden.other"));
}

static void t_the_viewer_is_nobody_at_the_other_door_and_no_person(ctest_t *test) {
    may_needs needs = viewer_needs(1);
    may_asking asking = viewer_asks(MAY_DOOR_CLAUDE);
    CHECK(test, !viewer_may(&needs, &asking, "garden.look"));
    asking = viewer_asks(MAY_DOOR_PAGE);
    asking.person = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    CHECK(test, !viewer_may(&needs, &asking, "garden.look"));
    CHECK(test, !viewer_may(&needs, &asking, "garden.see"));
}

static void t_the_viewer_holds_no_area_and_gives_no_kept_argument(ctest_t *test) {
    static const may_argument_row rows[1] = {{.action = "garden.look", .argument = "depth", .term = {1, 1, 0}}};
    may_needs needs = viewer_needs(1);
    may_asking asking = viewer_asks(MAY_DOOR_PAGE);
    needs.arguments = rows;
    needs.argument_count = 1;
    CHECK(test, !may_argument(&needs, &asking, core_str_from_cstr("garden.look"), core_str_from_cstr("depth")));
    for (uint16_t area = 1; area <= KIT_AREAS; area++) CHECK(test, !may_holds(needs.areas, &asking, area, MAY_SEE));
}

static void viewer_fault(ctest_t *test, const char *const *named, size_t count, const char *want) {
    may_needs needs = viewer_needs(0);
    const char *problem = NULL;
    needs.viewer = named;
    needs.viewer_count = count;
    CHECK_EQ_U64(test, may_needs_sound(&needs, &problem), want[0] == '\0');
    CHECK_EQ_STR(test, problem, want);
}

static void t_a_list_for_the_viewer_holds_each_look_once_and_no_change(ctest_t *test) {
    static const char *const good[2] = {"garden.look", "garden.other"};
    static const char *const twice[2] = {"garden.look", "garden.look"};
    static const char *const unknown[1] = {"garden.new"};
    viewer_fault(test, good, 2, "");
    viewer_fault(test, NULL, 0, "");
    viewer_fault(test, NULL, 1, "there is no list for the viewer");
    viewer_fault(test, twice, 2, "the viewer has an action twice");
    viewer_fault(test, unknown, 1, "the viewer has an action without a need");
    for (size_t index = 0; index < VIEWER_NAMED; index++) {
        viewer_fault(test, &viewer_named[index], 1, index == VIEWER_CHANGE ? "the viewer has more than a look" : "");
    }
}

CTEST_SUITE("may_viewer", {"the_viewer_sees_only_what_is_named", t_the_viewer_sees_only_what_is_named},
            {"a_name_opens_a_look_of_any_kind_and_never_a_change", t_a_name_opens_a_look_of_any_kind_and_never_a_change},
            {"the_viewer_is_nobody_at_the_other_door_and_no_person", t_the_viewer_is_nobody_at_the_other_door_and_no_person},
            {"the_viewer_holds_no_area_and_gives_no_kept_argument", t_the_viewer_holds_no_area_and_gives_no_kept_argument},
            {"a_list_for_the_viewer_holds_each_look_once_and_no_change", t_a_list_for_the_viewer_holds_each_look_once_and_no_change})
