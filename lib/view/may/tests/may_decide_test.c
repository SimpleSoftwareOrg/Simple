#include "ctest/ctest.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/may/tests/may_kit.h"

enum { ROWS = 8 };

static const char undecided[] = "Refused: nobody has decided yet who may use this. Nothing changed.";
static const char questions[] = "Refused: this server does not check who calls, so it answers only questions. Nothing changed.";
static const char unlisted[] = "You are not on the people list. Ask an owner.";
static const char page_only[] = "Refused: this is done only on the page. Nothing changed.";
static const char owner_only[] = "Refused: only an owner can do this. Nothing changed.";

static const may_need decide_rows[ROWS] = {
    {.action = "garden.look", .kind = MAY_BASIC},
    {.action = "garden.own", .kind = MAY_OWN, .writes = 1},
    {.action = "garden.sell", .kind = MAY_OWNER, .writes = 1},
    {.action = "garden.close", .kind = MAY_OWNER, .writes = 1, .term = {{1, 2, 0}}},
    {.action = "garden.count", .kind = MAY_AREA, .rule = MAY_ALL, .term = {{1, 1, 0}, {2, 1, 0}, {3, 2, 0}}},
    {.action = "garden.either", .kind = MAY_AREA, .rule = MAY_ANY, .term = {{1, 1, 0}, {2, 2, 0}, {3, 2, 0}}},
    {.action = "garden.standard", .kind = MAY_BASIC, .writes = 1, .door = MAY_DOOR_PAGE_ONLY},
    {.action = "garden.held", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1, .door = MAY_DOOR_HELD, .term = {{1, 2, 0}}},
};

static may_verdict decide(const may_asking *asking, const char *action) {
    return may_decide(may_kit_needs(decide_rows, ROWS, KIT_ALL_ARMED), asking, core_str_from_cstr(action));
}

static void check_refused(ctest_t *test, may_verdict got, const char *text) {
    CHECK(test, !got.allowed);
    CHECK(test, !got.hold);
    CHECK_EQ_STR(test, got.text, text);
}

static void check_allowed(ctest_t *test, may_verdict got, bool hold) {
    CHECK(test, got.allowed);
    CHECK_EQ_I64(test, got.hold, hold);
    CHECK_EQ_STR(test, got.text, "");
}

static void t_an_action_without_a_need_is_refused_to_an_owner(ctest_t *test) {
    may_person *owner = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    for (uint8_t door = 1; door <= 2; door++) {
        may_asking asking = may_kit_asks(owner, door);
        check_refused(test, decide(&asking, "garden.unknown"), undecided);
        check_refused(test, decide(&asking, "garden.loo"), undecided);
        check_refused(test, decide(&asking, "garden.looks"), undecided);
        check_refused(test, decide(&asking, ""), undecided);
    }
}

static void check_broken_need(ctest_t *test, may_need need) {
    may_person *owner = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    need.action = "garden.broken";
    for (uint8_t door = 1; door <= 2; door++) {
        may_asking asking = may_kit_asks(owner, door);
        check_refused(test, may_decide(may_kit_needs(&need, 1, KIT_NONE_ARMED), &asking, core_str_from_cstr("garden.broken")), undecided);
        check_refused(test, may_decide(may_kit_needs(&need, 1, KIT_ALL_ARMED), &asking, core_str_from_cstr("garden.broken")), undecided);
    }
}

static void t_a_need_it_does_not_understand_is_refused_to_an_owner(ctest_t *test) {
    check_broken_need(test, (may_need){.kind = 0});
    check_broken_need(test, (may_need){.kind = 5});
    check_broken_need(test, (may_need){.kind = MAY_BASIC, .door = 3});
    check_broken_need(test, (may_need){.kind = MAY_BASIC, .writes = 2});
    check_broken_need(test, (may_need){.kind = MAY_AREA, .rule = 0, .term = {{1, 1, 0}}});
    check_broken_need(test, (may_need){.kind = MAY_AREA, .rule = 3, .term = {{1, 1, 0}}});
    check_broken_need(test, (may_need){.kind = MAY_AREA, .rule = MAY_ALL, .term = {{4, 1, 0}}});
    check_broken_need(test, (may_need){.kind = MAY_AREA, .rule = MAY_ALL, .term = {{1, 0, 0}}});
    check_broken_need(test, (may_need){.kind = MAY_AREA, .rule = MAY_ALL, .term = {{1, 3, 0}}});
    check_broken_need(test, (may_need){.kind = MAY_AREA, .rule = MAY_ANY, .term = {{1, 1, 0}, {4, 1, 0}}});
    check_broken_need(test, (may_need){.kind = MAY_AREA, .rule = MAY_ALL});
}

static void t_missing_tables_refuse(ctest_t *test) {
    may_person *owner = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    may_asking asking = may_kit_asks(owner, MAY_DOOR_CLAUDE);
    core_str_t count = core_str_from_cstr("garden.count");
    may_needs needs = *may_kit_needs(decide_rows, ROWS, KIT_ALL_ARMED);
    check_refused(test, may_decide(&needs, NULL, count), undecided);
    check_refused(test, may_decide(NULL, &asking, count), undecided);
    check_allowed(test, may_decide(&needs, &asking, count), false);
    needs.areas = NULL;
    check_refused(test, may_decide(&needs, &asking, count), undecided);
    needs = (may_needs){.areas = may_kit_areas(KIT_ALL_ARMED)};
    check_refused(test, may_decide(&needs, &asking, count), undecided);
}

static void t_the_reader_is_refused_everywhere(ctest_t *test) {
    may_person *owner = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    for (uint8_t door = 1; door <= 2; door++) {
        may_asking asking = may_kit_asks(owner, door);
        asking.caller = CALL_CALLER_READER;
        for (uint8_t row = 0; row < ROWS; row++) check_refused(test, decide(&asking, decide_rows[row].action), undecided);
    }
}

static void t_an_unknown_caller_or_door_is_refused(ctest_t *test) {
    may_person *owner = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    may_asking asking = may_kit_asks(owner, MAY_DOOR_CLAUDE);
    asking.caller = 0;
    check_refused(test, decide(&asking, "garden.look"), undecided);
    asking.caller = 4;
    check_refused(test, decide(&asking, "garden.look"), undecided);
    asking = may_kit_asks(owner, 0);
    check_refused(test, decide(&asking, "garden.look"), undecided);
    asking.door = 3;
    check_refused(test, decide(&asking, "garden.look"), undecided);
}

static void t_a_server_that_does_not_check_answers_questions_only(ctest_t *test) {
    may_asking asking = may_kit_asks(NULL, MAY_DOOR_CLAUDE);
    asking.caller = CALL_CALLER_LOGGED;
    check_allowed(test, decide(&asking, "garden.look"), false);
    check_allowed(test, decide(&asking, "garden.count"), false);
    check_allowed(test, decide(&asking, "garden.own"), false);
    check_refused(test, decide(&asking, "garden.sell"), questions);
    check_refused(test, decide(&asking, "garden.close"), questions);
    check_refused(test, decide(&asking, "garden.held"), questions);
    check_refused(test, decide(&asking, "garden.standard"), page_only);
    asking.door = MAY_DOOR_PAGE;
    check_refused(test, decide(&asking, "garden.look"), undecided);
}

static void t_no_list_and_a_person_who_left_are_refused(ctest_t *test) {
    may_person *left = may_kit_person(MAY_IS_OWNER);
    may_person *nobody = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    nobody->person = 0;
    may_kit_give(left, 1, 2, 0);
    for (uint8_t door = 1; door <= 2; door++) {
        may_asking missing = may_kit_asks(NULL, door);
        may_asking gone = may_kit_asks(left, door);
        may_asking zero = may_kit_asks(nobody, door);
        for (uint8_t row = 0; row < ROWS; row++) {
            check_refused(test, decide(&missing, decide_rows[row].action), unlisted);
            check_refused(test, decide(&gone, decide_rows[row].action), unlisted);
            check_refused(test, decide(&zero, decide_rows[row].action), unlisted);
        }
    }
}

static void t_an_empty_owner_list_refuses_every_person(ctest_t *test) {
    static may_people people;
    for (uint32_t number = 1; number <= 128; number++) {
        may_person *person = may_kit_holder(1, 2, 0);
        person->person = number;
        CHECK(test, may_people_put(may_kit_areas(KIT_ALL_ARMED), &people, person));
    }
    for (uint32_t number = 1; number <= 128; number++) {
        may_asking asking = may_kit_asks(may_people_find(&people, number), MAY_DOOR_CLAUDE);
        check_refused(test, decide(&asking, "garden.sell"), owner_only);
        check_refused(test, decide(&asking, "garden.close"), owner_only);
        asking.door = MAY_DOOR_PAGE;
        check_refused(test, decide(&asking, "garden.sell"), owner_only);
        check_refused(test, decide(&asking, "garden.close"), owner_only);
    }
}

static void t_an_owner_need_on_the_page_waits_for_its_area(ctest_t *test) {
    may_person *owner = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    may_asking asking = may_kit_asks(owner, MAY_DOOR_PAGE);
    core_str_t close = core_str_from_cstr("garden.close");
    check_refused(test, may_decide(may_kit_needs(decide_rows, ROWS, KIT_NONE_ARMED), &asking, close), "no change plants");
    check_allowed(test, may_decide(may_kit_needs(decide_rows, ROWS, KIT_PLANTS_ARMED), &asking, close), false);
}

static void t_a_deed_of_the_page_is_refused_to_claude(ctest_t *test) {
    may_person *owner = may_kit_person(MAY_IS_OWNER | MAY_IS_ACTIVE);
    may_asking asking = may_kit_asks(owner, MAY_DOOR_CLAUDE);
    check_refused(test, decide(&asking, "garden.standard"), page_only);
    asking.door = MAY_DOOR_PAGE;
    check_allowed(test, decide(&asking, "garden.standard"), false);
}

static void t_hold_stands_only_with_a_yes_at_claudes_door(ctest_t *test) {
    may_person *holder = may_kit_holder(1, 2, 0);
    may_person *other = may_kit_holder(1, 1, 0);
    may_asking asking = may_kit_asks(holder, MAY_DOOR_CLAUDE);
    check_allowed(test, decide(&asking, "garden.held"), true);
    asking.door = MAY_DOOR_PAGE;
    check_allowed(test, decide(&asking, "garden.held"), false);
    asking = may_kit_asks(other, MAY_DOOR_CLAUDE);
    check_refused(test, decide(&asking, "garden.held"), "no change plants");
}

static void t_all_three_terms_are_asked_and_the_first_missing_speaks(ctest_t *test) {
    may_person *person = may_kit_person(MAY_IS_ACTIVE);
    may_asking asking = may_kit_asks(person, MAY_DOOR_PAGE);
    check_refused(test, decide(&asking, "garden.count"), "no see plants");
    may_kit_give(person, 1, 1, 0);
    check_refused(test, decide(&asking, "garden.count"), "no see tools");
    may_kit_give(person, 2, 1, 0);
    check_refused(test, decide(&asking, "garden.count"), "no change water");
    may_kit_give(person, 3, 1, 0);
    check_refused(test, decide(&asking, "garden.count"), "no change water");
    person->rights[2].level = 2;
    check_allowed(test, decide(&asking, "garden.count"), false);
}

static void t_any_of_three_terms_is_enough_and_the_first_speaks(ctest_t *test) {
    for (uint8_t door = 1; door <= 2; door++) {
        may_person *nothing = may_kit_person(MAY_IS_ACTIVE);
        may_person *third = may_kit_holder(3, 2, 0);
        may_person *too_low = may_kit_holder(3, 1, 0);
        may_asking asking = may_kit_asks(nothing, door);
        check_refused(test, decide(&asking, "garden.either"), "no see plants");
        asking.person = too_low;
        check_refused(test, decide(&asking, "garden.either"), "no see plants");
        asking.person = third;
        check_allowed(test, decide(&asking, "garden.either"), false);
    }
}

static may_verdict decide_third(const may_asking *asking, uint8_t row) {
    static const may_need rows[] = {
        {.action = "garden.any", .kind = MAY_AREA, .rule = MAY_ANY, .writes = 1, .term = {{1, 2, 0}, {2, 2, 0}, {3, 2, 0}}},
        {.action = "garden.all", .kind = MAY_AREA, .rule = MAY_ALL, .writes = 1, .term = {{1, 2, 0}, {2, 2, 0}, {3, 2, 0}}},
    };
    return may_decide(may_kit_needs(rows, 2, KIT_WATER_ARMED), asking, core_str_from_cstr(rows[row].action));
}

static void t_the_third_area_alone_brings_a_need_into_force(ctest_t *test) {
    may_asking nothing = may_kit_asks(may_kit_person(MAY_IS_ACTIVE), MAY_DOOR_CLAUDE);
    may_asking holder = may_kit_asks(may_kit_holder(3, 2, 0), MAY_DOOR_CLAUDE);
    may_asking logged = may_kit_asks(NULL, MAY_DOOR_CLAUDE);
    logged.caller = CALL_CALLER_LOGGED;
    check_refused(test, decide_third(&nothing, 0), "no change plants");
    check_refused(test, decide_third(&nothing, 1), "no change water");
    check_allowed(test, decide_third(&holder, 0), false);
    check_allowed(test, decide_third(&holder, 1), false);
    check_refused(test, decide_third(&logged, 0), questions);
    check_refused(test, decide_third(&logged, 1), questions);
}

CTEST_SUITE("may_decide",
    { "an_action_without_a_need_is_refused_to_an_owner", t_an_action_without_a_need_is_refused_to_an_owner },
    { "a_need_it_does_not_understand_is_refused_to_an_owner", t_a_need_it_does_not_understand_is_refused_to_an_owner },
    { "missing_tables_refuse", t_missing_tables_refuse },
    { "the_reader_is_refused_everywhere", t_the_reader_is_refused_everywhere },
    { "an_unknown_caller_or_door_is_refused", t_an_unknown_caller_or_door_is_refused },
    { "a_server_that_does_not_check_answers_questions_only", t_a_server_that_does_not_check_answers_questions_only },
    { "no_list_and_a_person_who_left_are_refused", t_no_list_and_a_person_who_left_are_refused },
    { "an_empty_owner_list_refuses_every_person", t_an_empty_owner_list_refuses_every_person },
    { "an_owner_need_on_the_page_waits_for_its_area", t_an_owner_need_on_the_page_waits_for_its_area },
    { "a_deed_of_the_page_is_refused_to_claude", t_a_deed_of_the_page_is_refused_to_claude },
    { "hold_stands_only_with_a_yes_at_claudes_door", t_hold_stands_only_with_a_yes_at_claudes_door },
    { "all_three_terms_are_asked_and_the_first_missing_speaks", t_all_three_terms_are_asked_and_the_first_missing_speaks },
    { "any_of_three_terms_is_enough_and_the_first_speaks", t_any_of_three_terms_is_enough_and_the_first_speaks },
    { "the_third_area_alone_brings_a_need_into_force", t_the_third_area_alone_brings_a_need_into_force })
