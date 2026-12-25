#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/may/tests/may_kit.h"

enum { NEEDS = 8, ASKERS = 12 };

typedef enum cell_asker {
    ASKER_WITHOUT_LIST,
    ASKER_WHO_LEFT,
    ASKER_WITH_NOTHING,
    ASKER_SEES_PLANTS,
    ASKER_CHANGES_PLANTS,
    ASKER_CHANGES_TOOLS,
    ASKER_SEES_ALL,
    ASKER_ENDED,
    ASKER_OWNER,
    ASKER_OWNER_WHO_LEFT,
    ASKER_READER,
    ASKER_LOGGED
} cell_asker;

static const may_need cell_needs[NEEDS] = {
    {.action = "garden.basic", .kind = MAY_BASIC},
    {.action = "garden.own", .kind = MAY_OWN, .writes = 1},
    {.action = "garden.owner", .kind = MAY_OWNER, .writes = 1},
    {.action = "garden.owner_of_plants", .kind = MAY_OWNER, .writes = 1, .term = {{1, 2, 0}}},
    {.action = "garden.see", .kind = MAY_AREA, .rule = MAY_ALL, .term = {{1, 1, 0}}},
    {.action = "garden.change", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1, .term = {{1, 2, 0}}},
    {.action = "garden.see_three", .kind = MAY_AREA, .rule = MAY_ALL, .term = {{1, 1, 0}, {2, 1, 0}, {3, 1, 0}}},
    {.action = "garden.change_either", .kind = MAY_AREA, .rule = MAY_ANY, .writes = 1, .term = {{1, 2, 0}, {2, 2, 0}}},
};

static const may_person cell_people[ASKERS] = {
    [ASKER_WHO_LEFT] = {.person = 4, .flags = 0, .count = 3, .rights = {{.area = 1, .level = 2}, {.area = 2, .level = 2}, {.area = 3, .level = 2}}},
    [ASKER_WITH_NOTHING] = {.person = 4, .flags = 2},
    [ASKER_SEES_PLANTS] = {.person = 4, .flags = 2, .count = 1, .rights = {{.area = 1, .level = 1}}},
    [ASKER_CHANGES_PLANTS] = {.person = 4, .flags = 2, .count = 1, .rights = {{.area = 1, .level = 2}}},
    [ASKER_CHANGES_TOOLS] = {.person = 4, .flags = 2, .count = 1, .rights = {{.area = 2, .level = 2}}},
    [ASKER_SEES_ALL] = {.person = 4, .flags = 2, .count = 3, .rights = {{.area = 1, .level = 1}, {.area = 2, .level = 1}, {.area = 3, .level = 1}}},
    [ASKER_ENDED] = {.person = 4, .flags = 2, .count = 1, .rights = {{.area = 1, .level = 2, .until_utc = 1000}}},
    [ASKER_OWNER] = {.person = 4, .flags = 3},
    [ASKER_OWNER_WHO_LEFT] = {.person = 4, .flags = 1},
    [ASKER_READER] = {.person = 4, .flags = 3},
    [ASKER_LOGGED] = {.person = 4, .flags = 3},
};

static char cell_answer(uint8_t need, uint8_t asker, uint8_t door, uint32_t armed) {
    may_asking asking = may_kit_asks(asker == ASKER_WITHOUT_LIST ? NULL : &cell_people[asker], door);
    if (asker == ASKER_READER) asking.caller = CALL_CALLER_READER;
    if (asker == ASKER_LOGGED) asking.caller = CALL_CALLER_LOGGED;
    const may_needs *needs = may_kit_needs(cell_needs, NEEDS, armed);
    return may_decide(needs, &asking, core_str_from_cstr(cell_needs[need].action)).allowed ? 'y' : '.';
}

static void cell_check(ctest_t *test, uint8_t door, uint32_t armed, const char *const *want) {
    for (uint8_t need = 0; need < NEEDS; need++) {
        char got[ASKERS + 1] = {0};
        for (uint8_t asker = 0; asker < ASKERS; asker++) got[asker] = cell_answer(need, asker, door, armed);
        CHECK_EQ_STR(test, got, want[need]);
    }
}

static void t_the_page_with_no_area_in_force(ctest_t *test) {
    static const char *const want[NEEDS] = {
        "..yyyyyyy...",
        "..yyyyyyy...",
        "........y...",
        "............",
        "............",
        "............",
        "............",
        "............",
    };
    cell_check(test, MAY_DOOR_PAGE, KIT_NONE_ARMED, want);
}

static void t_the_page_with_one_area_in_force(ctest_t *test) {
    static const char *const want[NEEDS] = {
        "..yyyyyyy...",
        "..yyyyyyy...",
        "........y...",
        "........y...",
        "...yy.y.y...",
        "....y...y...",
        "............",
        "....y...y...",
    };
    cell_check(test, MAY_DOOR_PAGE, KIT_PLANTS_ARMED, want);
}

static void t_the_page_with_every_area_in_force(ctest_t *test) {
    static const char *const want[NEEDS] = {
        "..yyyyyyy...",
        "..yyyyyyy...",
        "........y...",
        "........y...",
        "...yy.y.y...",
        "....y...y...",
        "......y.y...",
        "....yy..y...",
    };
    cell_check(test, MAY_DOOR_PAGE, KIT_ALL_ARMED, want);
}

static void t_claude_with_no_area_in_force(ctest_t *test) {
    static const char *const want[NEEDS] = {
        "..yyyyyyy..y",
        "..yyyyyyy..y",
        "........y...",
        "..yyyyyyy..y",
        "..yyyyyyy..y",
        "..yyyyyyy..y",
        "..yyyyyyy..y",
        "..yyyyyyy..y",
    };
    cell_check(test, MAY_DOOR_CLAUDE, KIT_NONE_ARMED, want);
}

static void t_claude_with_one_area_in_force(ctest_t *test) {
    static const char *const want[NEEDS] = {
        "..yyyyyyy..y",
        "..yyyyyyy..y",
        "........y...",
        "........y...",
        "...yy.y.y..y",
        "....y...y...",
        "...yy.y.y..y",
        "....yy..y...",
    };
    cell_check(test, MAY_DOOR_CLAUDE, KIT_PLANTS_ARMED, want);
}

static void t_claude_with_every_area_in_force(ctest_t *test) {
    static const char *const want[NEEDS] = {
        "..yyyyyyy..y",
        "..yyyyyyy..y",
        "........y...",
        "........y...",
        "...yy.y.y..y",
        "....y...y...",
        "......y.y..y",
        "....yy..y...",
    };
    cell_check(test, MAY_DOOR_CLAUDE, KIT_ALL_ARMED, want);
}

static void t_the_values_are_these_numbers(ctest_t *test) {
    CHECK_EQ_I64(test, MAY_SEE, 1);
    CHECK_EQ_I64(test, MAY_CHANGE, 2);
    CHECK_EQ_I64(test, MAY_BASIC, 1);
    CHECK_EQ_I64(test, MAY_OWN, 2);
    CHECK_EQ_I64(test, MAY_OWNER, 3);
    CHECK_EQ_I64(test, MAY_AREA, 4);
    CHECK_EQ_I64(test, MAY_ALL, 1);
    CHECK_EQ_I64(test, MAY_ANY, 2);
    CHECK_EQ_I64(test, MAY_IS_OWNER, 1);
    CHECK_EQ_I64(test, MAY_IS_ACTIVE, 2);
    CHECK_EQ_U64(test, sizeof(may_right), 16);
    CHECK_EQ_U64(test, sizeof(may_person), 264);
    CHECK_EQ_U64(test, sizeof(may_people), 33800);
}

CTEST_SUITE("may_cells",
    { "the_page_with_no_area_in_force", t_the_page_with_no_area_in_force },
    { "the_page_with_one_area_in_force", t_the_page_with_one_area_in_force },
    { "the_page_with_every_area_in_force", t_the_page_with_every_area_in_force },
    { "claude_with_no_area_in_force", t_claude_with_no_area_in_force },
    { "claude_with_one_area_in_force", t_claude_with_one_area_in_force },
    { "claude_with_every_area_in_force", t_claude_with_every_area_in_force },
    { "the_values_are_these_numbers", t_the_values_are_these_numbers })
