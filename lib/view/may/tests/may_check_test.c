#include "ctest/ctest.h"
#include "lib/view/may/tests/may_kit.h"

static const char no_needs[] = "there is no table of needs";
static const char no_areas[] = "there is no table of areas";
static const char no_sentence[] = "an area has no sentence";

static void check_problem(ctest_t *test, const may_needs *needs, const char *want) {
    const char *problem = NULL;
    CHECK_EQ_I64(test, may_needs_sound(needs, &problem), want[0] == '\0');
    CHECK_EQ_STR(test, problem, want);
}

static void check_need(ctest_t *test, may_need need, const char *want) {
    if (need.action == NULL) need.action = "garden.one";
    check_problem(test, may_kit_needs(&need, 1, 0), want);
}

static void t_sound_needs_of_every_kind(ctest_t *test) {
    check_need(test, (may_need){.kind = MAY_BASIC}, "");
    check_need(test, (may_need){.kind = MAY_OWN, .writes = 1, .door = MAY_DOOR_HELD}, "");
    check_need(test, (may_need){.kind = MAY_OWNER, .writes = 1, .door = MAY_DOOR_PAGE_ONLY}, "");
    check_need(test, (may_need){.kind = MAY_OWNER, .term = {{1, 2, 0}}}, "");
    check_need(test, (may_need){.kind = MAY_AREA, .rule = MAY_ALL, .term = {{1, 1, 0}, {2, 1, 0}, {3, 1, 0}}}, "");
    check_need(test, (may_need){.kind = MAY_AREA, .rule = MAY_ANY, .term = {{1, 2, 0}, {2, 2, 0}}}, "");
}

static void t_a_need_of_another_form_is_named(ctest_t *test) {
    check_need(test, (may_need){.kind = 0}, "a need has an unknown kind");
    check_need(test, (may_need){.kind = 5}, "a need has an unknown kind");
    check_need(test, (may_need){.kind = MAY_BASIC, .rule = 3}, "a need has an unknown rule");
    check_need(test, (may_need){.kind = MAY_BASIC, .door = 3}, "a need has an unknown door");
    check_need(test, (may_need){.kind = MAY_BASIC, .writes = 2}, "a need says neither read nor write");
    check_need(test, (may_need){.kind = MAY_BASIC, .term = {{1, 1, 0}}}, "a need without areas has a term");
    check_need(test, (may_need){.kind = MAY_OWN, .term = {{1, 1, 0}}}, "a need without areas has a term");
    check_need(test, (may_need){.kind = MAY_OWNER, .term = {{1, 2, 0}, {2, 2, 0}}}, "an owner need has more than one term");
    check_need(test, (may_need){.kind = MAY_AREA, .rule = MAY_ALL}, "an area need has no term");
    check_need(test, (may_need){.kind = MAY_AREA, .term = {{1, 1, 0}}}, "an area need has no rule");
}

static void t_a_term_of_another_form_is_named(ctest_t *test) {
    may_need need = {.kind = MAY_AREA, .rule = MAY_ALL, .term = {{1, 1, 0}, {0, 0, 0}, {2, 1, 0}}};
    check_need(test, need, "there is a gap between the terms");
    need.term[2] = (may_term){0};
    need.term[0] = (may_term){4, 1, 0};
    check_need(test, need, "a term has an area that is not in the table");
    need.term[0] = (may_term){0, 1, 0};
    check_need(test, need, "a term has an area that is not in the table");
    need.term[0] = (may_term){1, 0, 0};
    check_need(test, need, "a term has an unknown level");
    need.term[0] = (may_term){1, 3, 0};
    check_need(test, need, "a term has an unknown level");
    need.term[0] = (may_term){1, 1, 1};
    check_need(test, need, "a term has a reserved byte set");
}

static void t_an_action_is_two_words_with_a_dot(ctest_t *test) {
    static const char *const bad[] = {"garden", ".look", "garden.", "garden.look.up", "Garden.look", "garden look.up", ""};
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        check_need(test, (may_need){.action = bad[index], .kind = MAY_BASIC}, "an action is not two words with a dot");
    }
    check_need(test, (may_need){.action = "g2.look_up", .kind = MAY_BASIC}, "");
}

static void t_an_action_stands_once_over_all_parts(ctest_t *test) {
    static const may_need first[] = {{.action = "garden.one", .kind = MAY_BASIC}, {.action = "garden.two", .kind = MAY_BASIC}};
    static const may_need second[] = {{.action = "garden.three", .kind = MAY_BASIC}, {.action = "garden.two", .kind = MAY_OWNER}};
    const may_need *parts[] = {first, second};
    size_t counts[] = {2, 1};
    may_needs needs = {.parts = parts, .part_counts = counts, .part_count = 2, .areas = may_kit_areas(0)};
    check_problem(test, &needs, "");
    CHECK(test, may_need_of(&needs, core_str_from_cstr("garden.three")) == &second[0]);
    CHECK(test, may_need_of(&needs, core_str_from_cstr("garden.four")) == NULL);
    counts[1] = 2;
    check_problem(test, &needs, "an action stands twice");
    parts[1] = NULL;
    check_problem(test, &needs, "a part of the needs is missing");
}

static void t_a_missing_table_is_named(ctest_t *test) {
    static const may_need row = {.action = "garden.one", .kind = MAY_BASIC};
    may_needs needs = *may_kit_needs(&row, 1, 0);
    check_problem(test, NULL, no_needs);
    check_problem(test, may_kit_needs(&row, 0, 0), no_needs);
    needs.areas = NULL;
    check_problem(test, &needs, no_areas);
    needs = (may_needs){.areas = may_kit_areas(0)};
    check_problem(test, &needs, no_needs);
}

static void check_area(ctest_t *test, may_area second, const char *want) {
    static const may_need row = {.action = "garden.one", .kind = MAY_BASIC};
    may_area rows[] = {{.number = 1, .name = "plants", .says = "s", .no_see = "n", .no_change = "c"}, second};
    may_areas areas = {.rows = rows, .count = 2};
    may_needs needs = *may_kit_needs(&row, 1, 0);
    needs.areas = &areas;
    check_problem(test, &needs, want);
}

static void t_an_area_of_another_form_is_named(ctest_t *test) {
    static const char number_or_switch[] = "an area has no number or an unknown switch";
    may_area good = {.number = 2, .armed = 1, .name = "tools", .says = "s", .no_see = "n", .no_change = "c"};
    may_area bad = good;
    check_area(test, good, "");
    bad.number = 1;
    check_area(test, bad, "an area stands twice");
    bad.number = 0;
    check_area(test, bad, number_or_switch);
    bad = good;
    bad.name = "plants";
    check_area(test, bad, "an area stands twice");
    bad.name = "Tools";
    check_area(test, bad, "an area has no name");
    bad = good;
    bad.armed = 2;
    check_area(test, bad, number_or_switch);
}

static void t_an_area_without_a_sentence_is_named(ctest_t *test) {
    may_area good = {.number = 2, .name = "tools", .says = "s", .no_see = "n", .no_change = "c"};
    may_area bad = good;
    bad.says = NULL;
    check_area(test, bad, no_sentence);
    bad = good;
    bad.no_see = "";
    check_area(test, bad, no_sentence);
    bad = good;
    bad.no_change = NULL;
    check_area(test, bad, no_sentence);
}

static void t_a_need_of_an_area_without_a_sentence_is_refused(ctest_t *test) {
    static const may_need row = {.action = "garden.one", .kind = MAY_AREA, .rule = MAY_ALL, .term = {{1, 1, 0}}};
    may_area silent = {.number = 1, .armed = 1, .name = "plants", .says = "s", .no_see = "n"};
    may_areas areas = {.rows = &silent, .count = 1};
    may_needs needs = *may_kit_needs(&row, 1, 0);
    may_person *owner = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    may_asking asking = may_kit_asks(owner, MAY_DOOR_PAGE);
    needs.areas = &areas;
    CHECK(test, !may_decide(&needs, &asking, core_str_from_cstr("garden.one")).allowed);
    silent.no_change = "c";
    CHECK(test, may_decide(&needs, &asking, core_str_from_cstr("garden.one")).allowed);
}

static void t_a_table_has_at_most_16_areas(ctest_t *test) {
    static may_area rows[17];
    static const char *const names[17] = {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "q"};
    static const may_need row = {.action = "garden.one", .kind = MAY_BASIC};
    may_areas areas = {.rows = rows, .count = 16};
    may_needs needs = *may_kit_needs(&row, 1, 0);
    for (uint16_t index = 0; index < 17; index++) {
        rows[index] = (may_area){.number = (uint16_t)(index + 1), .name = names[index], .says = "s", .no_see = "n", .no_change = "c"};
    }
    needs.areas = &areas;
    check_problem(test, &needs, "");
    areas.count = 17;
    check_problem(test, &needs, "there are too many areas");
    areas = (may_areas){.rows = NULL, .count = 1};
    check_problem(test, &needs, no_areas);
}

static void check_arguments(ctest_t *test, may_argument_row second, const char *want) {
    static const may_need row = {.action = "garden.one", .kind = MAY_BASIC};
    may_argument_row rows[] = {{.action = "garden.one", .argument = "spade", .term = {1, 1, 0}}, second};
    may_needs needs = *may_kit_needs(&row, 1, 0);
    needs.arguments = rows;
    needs.argument_count = 2;
    check_problem(test, &needs, want);
}

static void t_an_argument_of_another_form_is_named(ctest_t *test) {
    static const may_need row = {.action = "garden.one", .kind = MAY_BASIC};
    may_needs needs = *may_kit_needs(&row, 1, 0);
    check_arguments(test, (may_argument_row){.action = "garden.one", .argument = "hose", .term = {1, 2, 0}}, "");
    check_arguments(test, (may_argument_row){.action = "garden.one", .argument = "hose"}, "");
    check_arguments(test, (may_argument_row){.action = "garden.one", .argument = "hose", .term = {0, 1, 0}},
                    "a term has an area that is not in the table");
    check_arguments(test, (may_argument_row){.action = "garden.one", .argument = "spade", .term = {2, 1, 0}}, "an argument stands twice");
    check_arguments(test, (may_argument_row){.action = "garden.two", .argument = "hose", .term = {1, 1, 0}},
                    "an argument has an action without a need");
    check_arguments(test, (may_argument_row){.action = "garden.one", .term = {1, 1, 0}}, "an argument has no name");
    check_arguments(test, (may_argument_row){.action = "garden.one", .argument = "hose", .term = {4, 1, 0}},
                    "a term has an area that is not in the table");
    needs.argument_count = 1;
    check_problem(test, &needs, "there is no table of arguments");
}

CTEST_SUITE("may_check",
    { "sound_needs_of_every_kind", t_sound_needs_of_every_kind },
    { "a_need_of_another_form_is_named", t_a_need_of_another_form_is_named },
    { "a_term_of_another_form_is_named", t_a_term_of_another_form_is_named },
    { "an_action_is_two_words_with_a_dot", t_an_action_is_two_words_with_a_dot },
    { "an_action_stands_once_over_all_parts", t_an_action_stands_once_over_all_parts },
    { "a_missing_table_is_named", t_a_missing_table_is_named },
    { "an_area_of_another_form_is_named", t_an_area_of_another_form_is_named },
    { "an_area_without_a_sentence_is_named", t_an_area_without_a_sentence_is_named },
    { "a_need_of_an_area_without_a_sentence_is_refused", t_a_need_of_an_area_without_a_sentence_is_refused },
    { "a_table_has_at_most_16_areas", t_a_table_has_at_most_16_areas },
    { "an_argument_of_another_form_is_named", t_an_argument_of_another_form_is_named })
