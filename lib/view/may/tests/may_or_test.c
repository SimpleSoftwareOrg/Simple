#include "ctest/ctest.h"
#include "lib/view/may/tests/may_kit.h"

enum { OR_NEEDS = 2, OR_ASKERS = 5 };

static const may_need or_rows[OR_NEEDS] = {
    {.action = "garden.change", .kind = MAY_AREA, .rule = MAY_ANY, .writes = 1, .term = {{1, 2, 0}, {2, 2, 0}}},
    {.action = "garden.look", .kind = MAY_AREA, .rule = MAY_ANY, .term = {{1, 1, 0}, {2, 1, 0}}},
};

static may_person *or_person(uint8_t asker, uint8_t level) {
    if (asker == 1) return may_kit_holder(1, level, 0);
    if (asker == 2) return may_kit_holder(2, level, 0);
    if (asker == 3) return may_kit_holder(3, 2, 0);
    return may_kit_person(asker == 4 ? MAY_IS_OWNER | MAY_IS_ACTIVE : MAY_IS_ACTIVE);
}

static void check_or(ctest_t *test, uint8_t door, uint32_t armed, const char *want) {
    for (uint8_t need = 0; need < OR_NEEDS; need++) {
        char got[OR_ASKERS + 1] = {0};
        for (uint8_t asker = 0; asker < OR_ASKERS; asker++) {
            may_person *person = or_person(asker, or_rows[need].term[0].level);
            may_asking asking = may_kit_asks(person, door);
            const may_needs *needs = may_kit_needs(or_rows, OR_NEEDS, armed);
            got[asker] = may_decide(needs, &asking, core_str_from_cstr(or_rows[need].action)).allowed ? 'y' : '.';
        }
        CHECK_EQ_STR(test, got, want);
    }
}

static void t_claude_asks_from_the_first_area_in_force(ctest_t *test) {
    check_or(test, MAY_DOOR_CLAUDE, 0, "yyyyy");
    check_or(test, MAY_DOOR_CLAUDE, 4, "yyyyy");
    check_or(test, MAY_DOOR_CLAUDE, 1, ".yy.y");
    check_or(test, MAY_DOOR_CLAUDE, 2, ".yy.y");
    check_or(test, MAY_DOOR_CLAUDE, 3, ".yy.y");
}

static void t_the_page_counts_only_areas_in_force(ctest_t *test) {
    check_or(test, MAY_DOOR_PAGE, 0, ".....");
    check_or(test, MAY_DOOR_PAGE, 4, ".....");
    check_or(test, MAY_DOOR_PAGE, 1, ".y..y");
    check_or(test, MAY_DOOR_PAGE, 2, "..y.y");
    check_or(test, MAY_DOOR_PAGE, 3, ".yy.y");
}

static void t_seeing_is_not_enough_where_change_is_asked(ctest_t *test) {
    may_person *person = may_kit_holder(1, 1, 0);
    may_kit_give(person, 2, 1, 0);
    for (uint8_t door = 1; door <= 2; door++) {
        may_asking asking = may_kit_asks(person, door);
        may_verdict got = may_decide(may_kit_needs(or_rows, OR_NEEDS, 3), &asking, core_str_from_cstr("garden.change"));
        CHECK(test, !got.allowed);
        CHECK_EQ_STR(test, got.text, "no change plants");
    }
}

CTEST_SUITE("may_or",
    { "claude_asks_from_the_first_area_in_force", t_claude_asks_from_the_first_area_in_force },
    { "the_page_counts_only_areas_in_force", t_the_page_counts_only_areas_in_force },
    { "seeing_is_not_enough_where_change_is_asked", t_seeing_is_not_enough_where_change_is_asked })
