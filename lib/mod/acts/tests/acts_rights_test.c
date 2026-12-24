#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/acts/tests/acts_bench.h"

enum {
    ANNA = ACTS_BENCH_ANNA,
    BEN = ACTS_BENCH_BEN,
    CARA = ACTS_BENCH_CARA,
    DORA = ACTS_BENCH_DORA,
    EMIL = ACTS_BENCH_EMIL,
    NOBODY = ACTS_BENCH_NOBODY,
    EVERYBODY = 5
};

static uint64_t ask(uint16_t kind, uint32_t whose) {
    acts_asked event = acts_bench_question(kind, ACTS_PART_APPLICATION, 1);
    event.whose = whose;
    return acts_bench_ask(&event);
}

static bool may_agree(uint16_t kind, uint32_t whose, uint32_t person) {
    uint64_t act = ask(kind, whose);
    bool agreed;
    if (act == 0u || !acts_bench_agree(act, person, acts_bench_t0)) return false;
    agreed = acts_bench_agreed(act);
    if (!agreed && (acts_bench_row(act) != NULL || acts_bench_said(act) != ACTS_REFUSED)) return true;
    return acts_bench_end(act, ACTS_WITHDRAWN, acts_bench_t0) && agreed;
}

static uint32_t who_may(uint16_t kind, uint32_t whose) {
    uint32_t found = 0;
    for (uint32_t person = 1; person <= EVERYBODY; person++) {
        if (may_agree(kind, whose, person)) found = found * 10u + person;
    }
    return found;
}

static void t_only_an_owner_with_two_passkeys_agrees(ctest_t *test) {
    CHECK(test, acts_bench_open_with_people());
    for (uint16_t kind = ACTS_NEW_VERSION; kind <= ACTS_INTO_TEAM; kind++) {
        if (kind == ACTS_NEW_PASSKEY) continue;
        CHECK_EQ_U64(test, who_may(kind, 0), ANNA);
    }
    CHECK(test, acts_bench_add_key(60, CARA));
    CHECK_EQ_U64(test, who_may(ACTS_DELETE, BEN), ANNA * 10 + CARA);
}

static void t_an_agent_cannot_agree(ctest_t *test) {
    acts_asked question = acts_bench_question(ACTS_MONEY_LIMIT, ACTS_PART_MONEY, 1);
    acts_agreed yes;
    uint64_t act;
    question.asker_class = ACTS_ASKER_AGENT;
    question.asker = ANNA;
    CHECK(test, acts_bench_open_with_people());
    act = acts_bench_ask(&question);
    yes = acts_bench_yes(act, ANNA);
    yes.key = 99;
    CHECK(test, acts_bench_agree_with(&yes, acts_bench_t0));
    CHECK_EQ_U64(test, acts_bench_said(act), ACTS_REFUSED);
    act = acts_bench_ask(&question);
    yes = acts_bench_yes(act, ANNA);
    yes.key = acts_bench_key_of(BEN);
    CHECK(test, acts_bench_agree_with(&yes, acts_bench_t0));
    CHECK_EQ_U64(test, acts_bench_said(act), ACTS_REFUSED);
    question.asker = BEN;
    act = acts_bench_ask(&question);
    CHECK(test, acts_bench_agree(act, BEN, acts_bench_t0));
    CHECK_EQ_U64(test, acts_bench_said(act), ACTS_REFUSED);
    CHECK_EQ_U64(test, acts_bench_waiting()->count, 0);
}

static void t_a_person_of_the_team_agrees_to_a_release_of_this_project_only(ctest_t *test) {
    CHECK(test, acts_bench_open_with_people());
    CHECK_EQ_U64(test, who_may(ACTS_NEW_VERSION, ACTS_BENCH_TEAM), ANNA * 10 + DORA);
    CHECK_EQ_U64(test, who_may(ACTS_NEW_VERSION, ACTS_BENCH_OTHER_TEAM), ANNA * 10 + EMIL);
    CHECK_EQ_U64(test, who_may(ACTS_NEW_VERSION, DORA), ANNA);
    CHECK_EQ_U64(test, who_may(ACTS_DELETE, ACTS_BENCH_TEAM), ANNA);
    CHECK(test, acts_bench_leave(DORA, ACTS_BENCH_TEAM));
    CHECK_EQ_U64(test, who_may(ACTS_NEW_VERSION, ACTS_BENCH_TEAM), ANNA);
}

static void t_a_person_agrees_to_a_limit_on_the_own_key_and_not_on_another(ctest_t *test) {
    CHECK(test, acts_bench_open_with_people());
    CHECK_EQ_U64(test, who_may(ACTS_MONEY_LIMIT, BEN), ANNA * 10 + BEN);
    CHECK_EQ_U64(test, who_may(ACTS_MONEY_LIMIT, DORA), ANNA * 10 + DORA);
    CHECK_EQ_U64(test, who_may(ACTS_MONEY_LIMIT, CARA), ANNA);
}

static void t_a_new_passkey_is_agreed_by_its_person_and_nobody_else(ctest_t *test) {
    CHECK(test, acts_bench_open_with_people());
    CHECK_EQ_U64(test, who_may(ACTS_NEW_PASSKEY, BEN), BEN);
    CHECK_EQ_U64(test, who_may(ACTS_NEW_PASSKEY, CARA), CARA);
    CHECK_EQ_U64(test, who_may(ACTS_NEW_PASSKEY, 0), 0);
}

static void t_an_owner_who_was_removed_a_moment_ago_cannot_agree(ctest_t *test) {
    uint64_t act;
    acts_agreed yes;
    CHECK(test, acts_bench_open_with_people());
    act = ask(ACTS_DELETE, 0);
    yes = acts_bench_yes(act, ANNA);
    CHECK(test, acts_bench_remove_person(ANNA));
    CHECK(test, acts_bench_row(act) != NULL);
    CHECK(test, acts_bench_agree_with(&yes, acts_bench_t0));
    CHECK_EQ_U64(test, acts_bench_said(act), ACTS_REFUSED);
    CHECK(test, acts_bench_row(act) == NULL);
}

static void t_an_owner_whose_second_passkey_went_a_moment_ago_cannot_agree(ctest_t *test) {
    uint64_t act;
    CHECK(test, acts_bench_open_with_people());
    act = ask(ACTS_DELETE, 0);
    CHECK(test, acts_bench_remove_key(acts_bench_key_of(ANNA) + 1u, ANNA));
    CHECK(test, acts_bench_agree(act, ANNA, acts_bench_t0));
    CHECK_EQ_U64(test, acts_bench_said(act), ACTS_REFUSED);
}

static void t_somebody_without_a_place_here_cannot_agree(ctest_t *test) {
    uint64_t act;
    CHECK(test, acts_bench_open_with_people() && acts_bench_add_key(acts_bench_key_of(NOBODY), NOBODY));
    act = ask(ACTS_NEW_PASSKEY, NOBODY);
    CHECK(test, acts_bench_agree(act, NOBODY, acts_bench_t0));
    CHECK_EQ_U64(test, acts_bench_said(act), ACTS_REFUSED);
}

static void t_the_refusal_of_a_yes_names_its_question(ctest_t *test) {
    acts_ended heard;
    uint64_t act = acts_bench_open_with_people() ? ask(ACTS_DELETE, 0) : 0u;
    CHECK(test, act != 0u && acts_bench_agree(act, BEN, acts_bench_t0) && acts_bench_heard(act, &heard));
    CHECK_EQ_U64(test, heard.reference, 1);
    CHECK_EQ_U64(test, heard.asking_part, ACTS_PART_APPLICATION);
    CHECK_EQ_U64(test, heard.by_person, 0);
}

CTEST_SUITE("acts_rights", {"only_an_owner_with_two_passkeys_agrees", t_only_an_owner_with_two_passkeys_agrees},
            {"an_agent_cannot_agree", t_an_agent_cannot_agree},
            {"a_person_of_the_team_agrees_to_a_release_of_this_project_only",
             t_a_person_of_the_team_agrees_to_a_release_of_this_project_only},
            {"a_person_agrees_to_a_limit_on_the_own_key_and_not_on_another",
             t_a_person_agrees_to_a_limit_on_the_own_key_and_not_on_another},
            {"a_new_passkey_is_agreed_by_its_person_and_nobody_else", t_a_new_passkey_is_agreed_by_its_person_and_nobody_else},
            {"an_owner_who_was_removed_a_moment_ago_cannot_agree", t_an_owner_who_was_removed_a_moment_ago_cannot_agree},
            {"an_owner_whose_second_passkey_went_a_moment_ago_cannot_agree",
             t_an_owner_whose_second_passkey_went_a_moment_ago_cannot_agree},
            {"somebody_without_a_place_here_cannot_agree", t_somebody_without_a_place_here_cannot_agree},
            {"the_refusal_of_a_yes_names_its_question", t_the_refusal_of_a_yes_names_its_question})
