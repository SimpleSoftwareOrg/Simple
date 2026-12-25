#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/may/tests/may_kit.h"

static bool holds(const may_person *person, uint8_t door, uint32_t armed, uint8_t level) {
    may_asking asking = may_kit_asks(person, door);
    return may_holds(may_kit_areas(armed), &asking, KIT_PLANTS, level);
}

static void check_levels(ctest_t *test, const may_person *person, bool sees, bool changes) {
    for (uint8_t door = 1; door <= 2; door++) {
        CHECK_EQ_I64(test, holds(person, door, KIT_PLANTS_ARMED, 1), sees);
        CHECK_EQ_I64(test, holds(person, door, KIT_PLANTS_ARMED, 2), changes);
        CHECK(test, !holds(person, door, KIT_PLANTS_ARMED, 0));
        CHECK(test, !holds(person, door, KIT_PLANTS_ARMED, 3));
    }
}

static void t_a_level_holds_itself_and_what_is_below(ctest_t *test) {
    may_person *nothing = may_kit_person(MAY_IS_ACTIVE);
    may_person *sees = may_kit_holder(1, 1, 0);
    may_person *changes = may_kit_holder(1, 2, 0);
    may_person *other_area = may_kit_holder(2, 2, 0);
    may_person *strange = may_kit_holder(1, 3, 0);
    may_person *owner = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    may_person *left = may_kit_person(MAY_IS_OWNER);
    may_kit_give(left, 1, 2, 0);
    check_levels(test, nothing, false, false);
    check_levels(test, sees, true, false);
    check_levels(test, changes, true, true);
    check_levels(test, other_area, false, false);
    check_levels(test, strange, false, false);
    check_levels(test, owner, true, true);
    check_levels(test, left, false, false);
    check_levels(test, NULL, false, false);
}

static void t_an_area_not_in_force_is_held_by_nobody_on_the_page(ctest_t *test) {
    may_person *owner = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    may_person *nothing = may_kit_person(MAY_IS_ACTIVE);
    may_person *changes = may_kit_holder(1, 2, 0);
    for (uint8_t level = 1; level <= 2; level++) {
        CHECK(test, !holds(owner, MAY_DOOR_PAGE, KIT_TOOLS_ARMED, level));
        CHECK(test, !holds(changes, MAY_DOOR_PAGE, KIT_TOOLS_ARMED, level));
        CHECK(test, holds(owner, MAY_DOOR_CLAUDE, KIT_TOOLS_ARMED, level));
        CHECK(test, holds(nothing, MAY_DOOR_CLAUDE, KIT_TOOLS_ARMED, level));
        CHECK(test, !holds(NULL, MAY_DOOR_CLAUDE, KIT_TOOLS_ARMED, level));
    }
}

static bool holds_until(int64_t until_s, int64_t now_s) {
    may_person *person = may_kit_holder(1, 2, until_s);
    may_asking page = may_kit_asks(person, MAY_DOOR_PAGE);
    may_asking claude = may_kit_asks(person, MAY_DOOR_CLAUDE);
    page.now_s = now_s;
    claude.now_s = now_s;
    const may_areas *areas = may_kit_areas(KIT_ALL_ARMED);
    bool held = may_holds(areas, &page, 1, 2);
    return held == may_holds(areas, &claude, 1, 2) && held;
}

static void t_a_right_ends_at_its_second(ctest_t *test) {
    CHECK(test, holds_until(1000, 999));
    CHECK(test, !holds_until(1000, 1000));
    CHECK(test, !holds_until(1000, 1001));
    CHECK(test, holds_until(0, 1000));
    CHECK(test, holds_until(0, INT64_MAX));
}

static void t_an_unknown_time_ends_every_right_with_an_end(ctest_t *test) {
    CHECK(test, !holds_until(1000, INT64_MAX));
    CHECK(test, !holds_until(INT64_MAX, INT64_MAX));
    CHECK(test, !holds_until(1000, 0));
    CHECK(test, !holds_until(1000, -1));
    CHECK(test, holds_until(1000, 1));
    CHECK(test, !holds_until(-1, -2));
}

static void t_the_logged_caller_sees_at_claudes_door_only(ctest_t *test) {
    may_asking asking = may_kit_asks(NULL, MAY_DOOR_CLAUDE);
    asking.caller = CALL_CALLER_LOGGED;
    CHECK(test, may_holds(may_kit_areas(1), &asking, 1, 1));
    CHECK(test, !may_holds(may_kit_areas(1), &asking, 1, 2));
    CHECK(test, may_holds(may_kit_areas(0), &asking, 1, 2));
    asking.door = MAY_DOOR_PAGE;
    CHECK(test, !may_holds(may_kit_areas(1), &asking, 1, 1));
}

static void t_unknown_callers_doors_and_areas_hold_nothing(ctest_t *test) {
    may_person *owner = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    may_asking asking = may_kit_asks(owner, MAY_DOOR_CLAUDE);
    const may_areas *areas = may_kit_areas(0);
    CHECK(test, may_holds(areas, &asking, 3, 1));
    CHECK(test, !may_holds(areas, &asking, 0, 1));
    CHECK(test, !may_holds(areas, &asking, 4, 1));
    CHECK(test, !may_holds(NULL, &asking, 1, 1));
    CHECK(test, !may_holds(areas, NULL, 1, 1));
    asking.caller = CALL_CALLER_READER;
    CHECK(test, !may_holds(areas, &asking, 1, 1));
    asking = may_kit_asks(owner, 3);
    CHECK(test, !may_holds(areas, &asking, 1, 1));
}

static void t_no_door_but_the_two_holds_an_area_in_force(ctest_t *test) {
    static const uint8_t doors[] = {0, 3, 255};
    may_person *owner = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    may_person *changes = may_kit_holder(1, 2, 0);
    for (size_t index = 0; index < sizeof doors / sizeof doors[0]; index++) {
        may_asking logged = may_kit_asks(NULL, doors[index]);
        logged.caller = CALL_CALLER_LOGGED;
        CHECK(test, !holds(owner, doors[index], KIT_ALL_ARMED, 1));
        CHECK(test, !holds(owner, doors[index], KIT_ALL_ARMED, 2));
        CHECK(test, !holds(changes, doors[index], KIT_ALL_ARMED, 1));
        CHECK(test, !holds(changes, doors[index], KIT_ALL_ARMED, 2));
        CHECK(test, !may_holds(may_kit_areas(KIT_ALL_ARMED), &logged, 1, 1));
    }
}

static void t_a_list_longer_than_16_gives_nothing(ctest_t *test) {
    may_person *person = may_kit_person(MAY_IS_ACTIVE);
    may_asking asking = may_kit_asks(person, MAY_DOOR_PAGE);
    for (uint16_t area = 1; area <= 16; area++) may_kit_give(person, area, 2, 0);
    CHECK(test, may_holds(may_kit_wide(), &asking, 1, 2));
    CHECK(test, may_holds(may_kit_wide(), &asking, 16, 2));
    person->count = 17;
    CHECK(test, !may_holds(may_kit_wide(), &asking, 1, 2));
    CHECK(test, !may_holds(may_kit_wide(), &asking, 16, 2));
}

static bool holds_nothing(const may_person *person) {
    static const may_need look = {.action = "garden.look", .kind = MAY_BASIC};
    for (uint8_t door = 1; door <= 2; door++) {
        may_asking asking = may_kit_asks(person, door);
        if (holds(person, door, KIT_ALL_ARMED, 1) || holds(person, door, KIT_NONE_ARMED, 1)) return false;
        if (may_decide(may_kit_needs(&look, 1, KIT_ALL_ARMED), &asking, core_str_from_cstr("garden.look")).allowed) return false;
    }
    return true;
}

static void t_a_raw_head_of_another_form_gives_nothing(ctest_t *test) {
    may_person *owner = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    CHECK(test, !holds_nothing(owner));
    owner->person = 129;
    CHECK(test, holds_nothing(owner));
    owner->person = 0;
    CHECK(test, holds_nothing(owner));
    owner->person = 128;
    CHECK(test, !holds_nothing(owner));
    owner->flags = 7;
    CHECK(test, holds_nothing(owner));
    owner->flags = 3;
    owner->reserved = 1;
    CHECK(test, holds_nothing(owner));
}

static bool raw_right_gives_nothing(may_right second) {
    may_person *person = may_kit_holder(1, 2, 0);
    person->rights[1] = second;
    person->count = 2;
    return holds_nothing(person);
}

static void t_a_raw_right_of_another_form_spoils_the_list(ctest_t *test) {
    static const may_right bad[] = {
        {.area = 1, .level = 2},
        {.area = 0, .level = 2},
        {.area = 4, .level = 2},
        {.area = 2, .level = 0},
        {.area = 2, .level = 3},
        {.area = 2, .level = 2, .reserved = 1},
        {.area = 2, .level = 2, .reserved_end = 1},
        {.area = 2, .level = 2, .until_s = 4102444800},
        {.area = 2, .level = 2, .until_s = -1},
    };
    CHECK(test, !raw_right_gives_nothing((may_right){.area = 2, .level = 2, .until_s = 4102444799}));
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK(test, raw_right_gives_nothing(bad[index]));
}

static void t_a_table_of_16_areas_is_read_and_of_17_is_not(ctest_t *test) {
    static may_area rows[17];
    may_areas areas = {.rows = rows, .count = 16};
    for (uint16_t index = 0; index < 17; index++) rows[index] = (may_area){.number = (uint16_t)(index + 1), .name = "same"};
    CHECK(test, may_area_of(&areas, 16) == &rows[15]);
    CHECK(test, may_area_of(&areas, 17) == NULL);
    CHECK(test, may_area_named(&areas, core_str_from_cstr("same")) == &rows[0]);
    CHECK(test, may_area_named(&areas, core_str_from_cstr("other")) == NULL);
    CHECK(test, may_area_named(&areas, core_str_from_cstr("")) == NULL);
    areas.count = 17;
    CHECK(test, may_area_of(&areas, 1) == NULL);
    CHECK(test, may_area_named(&areas, core_str_from_cstr("same")) == NULL);
}

CTEST_SUITE("may_holds",
    { "a_level_holds_itself_and_what_is_below", t_a_level_holds_itself_and_what_is_below },
    { "an_area_not_in_force_is_held_by_nobody_on_the_page", t_an_area_not_in_force_is_held_by_nobody_on_the_page },
    { "a_right_ends_at_its_second", t_a_right_ends_at_its_second },
    { "an_unknown_time_ends_every_right_with_an_end", t_an_unknown_time_ends_every_right_with_an_end },
    { "the_logged_caller_sees_at_claudes_door_only", t_the_logged_caller_sees_at_claudes_door_only },
    { "unknown_callers_doors_and_areas_hold_nothing", t_unknown_callers_doors_and_areas_hold_nothing },
    { "no_door_but_the_two_holds_an_area_in_force", t_no_door_but_the_two_holds_an_area_in_force },
    { "a_list_longer_than_16_gives_nothing", t_a_list_longer_than_16_gives_nothing },
    { "a_raw_head_of_another_form_gives_nothing", t_a_raw_head_of_another_form_gives_nothing },
    { "a_raw_right_of_another_form_spoils_the_list", t_a_raw_right_of_another_form_spoils_the_list },
    { "a_table_of_16_areas_is_read_and_of_17_is_not", t_a_table_of_16_areas_is_read_and_of_17_is_not })
