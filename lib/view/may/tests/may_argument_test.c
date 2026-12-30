#include "ctest/ctest.h"
#include "lib/view/may/tests/may_kit.h"

enum { ARGUMENT_NEEDS = 2, ARGUMENT_ROWS = 4 };

static const may_need argument_needs[ARGUMENT_NEEDS] = {
    {.action = "garden.plant", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1, .term = {{1, 2, 0}}},
    {.action = "garden.look", .kind = MAY_BASIC},
};
static const may_argument_row argument_rows[ARGUMENT_ROWS] = {
    {.action = "garden.plant", .argument = "spade", .term = {2, 2, 0}},
    {.action = "garden.plant", .argument = "hose", .term = {3, 1, 0}},
    {.action = "garden.look", .argument = "spade", .term = {4, 1, 0}},
    {.action = "garden.plant", .argument = "colour"},
};

static bool argument_given(const may_person *person, uint8_t door, uint32_t armed, const char *argument) {
    may_needs needs = *may_kit_needs(argument_needs, ARGUMENT_NEEDS, armed);
    may_asking asking = may_kit_asks(person, door);
    needs.arguments = argument_rows;
    needs.argument_count = ARGUMENT_ROWS;
    return may_argument(&needs, &asking, core_str_from_cstr("garden.plant"), core_str_from_cstr(argument));
}

static void t_an_argument_needs_its_own_area_too(ctest_t *test) {
    may_person *plants = may_kit_holder(1, 2, 0);
    may_person *sees_tools = may_kit_holder(1, 2, 0);
    may_person *both = may_kit_holder(1, 2, 0);
    may_kit_give(sees_tools, 2, 1, 0);
    may_kit_give(both, 2, 2, 0);
    for (uint8_t door = 1; door <= 2; door++) {
        CHECK(test, !argument_given(plants, door, KIT_ALL_ARMED, "spade"));
        CHECK(test, !argument_given(sees_tools, door, KIT_ALL_ARMED, "spade"));
        CHECK(test, argument_given(both, door, KIT_ALL_ARMED, "spade"));
        CHECK(test, !argument_given(both, door, KIT_ALL_ARMED, "hose"));
        CHECK(test, argument_given(plants, door, KIT_ALL_ARMED, "colour"));
        CHECK(test, !argument_given(plants, door, KIT_ALL_ARMED, ""));
    }
    CHECK(test, argument_given(plants, MAY_DOOR_CLAUDE, KIT_PLANTS_ARMED, "spade"));
    CHECK(test, !argument_given(both, MAY_DOOR_PAGE, KIT_PLANTS_ARMED, "spade"));
}

static void t_an_argument_without_a_row_is_refused(ctest_t *test) {
    may_person *plants = may_kit_holder(1, 2, 0);
    for (uint8_t door = 1; door <= 2; door++) {
        CHECK(test, argument_given(plants, door, KIT_ALL_ARMED, "colour"));
        CHECK(test, !argument_given(plants, door, KIT_ALL_ARMED, "depth"));
        CHECK(test, !argument_given(plants, door, KIT_ALL_ARMED, "colours"));
    }
}

static void t_an_argument_never_opens_its_action(ctest_t *test) {
    may_person *tools = may_kit_holder(2, 2, 0);
    for (uint8_t door = 1; door <= 2; door++) {
        CHECK(test, !argument_given(tools, door, KIT_ALL_ARMED, "spade"));
        CHECK(test, !argument_given(tools, door, KIT_ALL_ARMED, "colour"));
        CHECK(test, !argument_given(NULL, door, KIT_ALL_ARMED, "colour"));
    }
}

static void t_an_argument_row_it_does_not_understand_refuses(ctest_t *test) {
    may_needs needs = *may_kit_needs(argument_needs, ARGUMENT_NEEDS, KIT_ALL_ARMED);
    may_person *owner = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    may_asking asking = may_kit_asks(owner, MAY_DOOR_CLAUDE);
    core_str_t look = core_str_from_cstr("garden.look");
    CHECK(test, !may_argument(&needs, &asking, look, core_str_from_cstr("spade")));
    needs.argument_count = ARGUMENT_ROWS;
    CHECK(test, !may_argument(&needs, &asking, look, core_str_from_cstr("spade")));
    needs.arguments = argument_rows;
    CHECK(test, !may_argument(&needs, &asking, look, core_str_from_cstr("spade")));
    CHECK(test, !may_argument(&needs, &asking, look, core_str_from_cstr("hose")));
}

CTEST_SUITE("may_argument",
    { "an_argument_needs_its_own_area_too", t_an_argument_needs_its_own_area_too },
    { "an_argument_without_a_row_is_refused", t_an_argument_without_a_row_is_refused },
    { "an_argument_never_opens_its_action", t_an_argument_never_opens_its_action },
    { "an_argument_row_it_does_not_understand_refuses", t_an_argument_row_it_does_not_understand_refuses })
