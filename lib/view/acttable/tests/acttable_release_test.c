#include "ctest/ctest.h"
#include "lib/view/acttable/tests/acttable_kit.h"

static void check_askers(ctest_t *test, acttable_kit_place place, acttable_reach reach, const acttable_kit_wanted *wanted) {
    for (uint32_t asker = 0; asker < ACTTABLE_KIT_ASKERS; asker++) {
        acttable_answer answer = acttable_kit_may(acttable_kit_row(place), (acttable_kit_asker)asker, reach);
        CHECK(test, acttable_kit_is(answer, wanted->reasons[asker], wanted == &acttable_kit_team ? ACTS_NEW_VERSION : 0));
    }
}

static void any_person_of_the_team_says_yes_to_more_people(ctest_t *test) {
    check_askers(test, ACTTABLE_KIT_TO_MORE_PEOPLE, ACTTABLE_A_SHARE, &acttable_kit_whose_team_or_owner);
    check_askers(test, ACTTABLE_KIT_TO_MORE_PEOPLE, ACTTABLE_ONE_PERSON, &acttable_kit_whose_team_or_owner);
}

static void any_person_of_the_team_sends_back(ctest_t *test) {
    for (uint32_t reach = ACTTABLE_NO_REACH; reach <= ACTTABLE_ALL_USERS + 1u; reach++) {
        check_askers(test, ACTTABLE_KIT_SEND_BACK, (acttable_reach)reach, &acttable_kit_whose_team_or_owner);
    }
}

static void to_more_people_needs_no_touch_for_a_share_and_never_reaches_all(ctest_t *test) {
    const acttable_row *row = acttable_kit_row(ACTTABLE_KIT_TO_MORE_PEOPLE);
    CHECK(test, acttable_kit_is(acttable_kit_may(row, ACTTABLE_KIT_WHOSE, ACTTABLE_ONE_PERSON), ACTTABLE_NO_REASON, 0));
    CHECK(test, acttable_kit_is(acttable_kit_may(row, ACTTABLE_KIT_WHOSE, ACTTABLE_A_SHARE), ACTTABLE_NO_REASON, 0));
    CHECK(test, acttable_kit_is(acttable_kit_may(row, ACTTABLE_KIT_WHOSE, ACTTABLE_ALL_USERS), ACTTABLE_NOT_OF_THIS_TEAM, 0));
    check_askers(test, ACTTABLE_KIT_TO_MORE_PEOPLE, ACTTABLE_ALL_USERS, &acttable_kit_team);
}

static void a_person_of_another_team_does_not(ctest_t *test) {
    static const acttable_kit_place places[] = {ACTTABLE_KIT_TO_MORE_PEOPLE, ACTTABLE_KIT_SEND_BACK};
    acttable_asker member = acttable_kit_who(ACTTABLE_KIT_MEMBER);
    acttable_facts facts = acttable_kit_facts(ACTTABLE_KIT_MEMBER, ACTTABLE_A_SHARE);
    for (uint32_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        const acttable_row *row = acttable_kit_row(places[index]);
        facts.team = true;
        CHECK(test, acttable_kit_is(acttable_may(row, &member, &facts), ACTTABLE_NO_REASON, 0));
        facts.team = false;
        CHECK(test, acttable_kit_is(acttable_may(row, &member, &facts), ACTTABLE_NOT_OF_THIS_TEAM, 0));
    }
}

static void to_all_users_still_needs_the_touch(ctest_t *test) {
    const acttable_row *row = acttable_kit_row(ACTTABLE_KIT_TO_MORE_PEOPLE);
    const acttable_rule *rule = acttable_rule_of(ACTTABLE_LIVE_ONLY_FOR_YOU, 0);
    acttable_answer pressed = acttable_kit_may(row, ACTTABLE_KIT_MEMBER, ACTTABLE_ALL_USERS);
    acttable_answer asked = acttable_kit_question(rule, ACTTABLE_KIT_MEMBER, ACTTABLE_ALL_USERS);
    CHECK_EQ_U64(test, pressed.verdict, ACTTABLE_TOUCH_FIRST);
    CHECK_EQ_U64(test, pressed.act, ACTS_NEW_VERSION);
    CHECK_EQ_U64(test, asked.verdict, ACTTABLE_TOUCH_FIRST);
    CHECK_EQ_U64(test, asked.act, ACTS_NEW_VERSION);
}

static void an_unknown_reach_is_no(ctest_t *test) {
    static const uint32_t reaches[] = {ACTTABLE_NO_REACH, ACTTABLE_ALL_USERS + 1u, UINT32_MAX};
    const acttable_row *row = acttable_kit_row(ACTTABLE_KIT_TO_MORE_PEOPLE);
    for (uint32_t index = 0; index < sizeof reaches / sizeof reaches[0]; index++) {
        for (uint32_t asker = 0; asker < ACTTABLE_KIT_ASKERS; asker++) {
            acttable_answer answer = acttable_kit_may(row, (acttable_kit_asker)asker, (acttable_reach)reaches[index]);
            CHECK(test, acttable_kit_is(answer, ACTTABLE_UNKNOWN_REACH, 0));
        }
    }
}

static void any_person_of_the_team_says_to_everybody_with_a_touch(ctest_t *test) {
    for (uint32_t reach = ACTTABLE_NO_REACH; reach <= ACTTABLE_ALL_USERS + 1u; reach++) {
        check_askers(test, ACTTABLE_KIT_TO_EVERYBODY, (acttable_reach)reach, &acttable_kit_team);
    }
}

static void a_change_of_nobody_belongs_to_nobody(ctest_t *test) {
    acttable_facts facts = {.reach = ACTTABLE_A_SHARE};
    acttable_asker nobody = {.kind = ACTS_ASKER_PERSON};
    acttable_asker member = acttable_kit_who(ACTTABLE_KIT_MEMBER);
    acttable_asker owner = acttable_kit_who(ACTTABLE_KIT_OWNER);
    const acttable_row *row = acttable_kit_row(ACTTABLE_KIT_TO_MORE_PEOPLE);
    CHECK(test, acttable_kit_is(acttable_may(row, &nobody, &facts), ACTTABLE_UNKNOWN_ASKER, 0));
    CHECK(test, acttable_kit_is(acttable_may(row, &member, &facts), ACTTABLE_NOT_OF_THIS_TEAM, 0));
    CHECK(test, acttable_kit_is(acttable_may(row, &owner, &facts), ACTTABLE_NO_REASON, 0));
}

CTEST_SUITE("acttable_release",
            {"any_person_of_the_team_says_yes_to_more_people", any_person_of_the_team_says_yes_to_more_people},
            {"any_person_of_the_team_sends_back", any_person_of_the_team_sends_back},
            {"to_more_people_needs_no_touch_for_a_share_and_never_reaches_all", to_more_people_needs_no_touch_for_a_share_and_never_reaches_all},
            {"a_person_of_another_team_does_not", a_person_of_another_team_does_not},
            {"to_all_users_still_needs_the_touch", to_all_users_still_needs_the_touch},
            {"an_unknown_reach_is_no", an_unknown_reach_is_no},
            {"any_person_of_the_team_says_to_everybody_with_a_touch", any_person_of_the_team_says_to_everybody_with_a_touch},
            {"a_change_of_nobody_belongs_to_nobody", a_change_of_nobody_belongs_to_nobody})
