#include <stdbool.h>
#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/mod/buildwork/catalog/tests/buildwork_kit.h"

typedef struct change {
    buildwork_kit_line line;
    const char *changes;
} change;

static void expect_all(ctest_t *test, const change *changes, size_t count, bool want) {
    for (size_t index = 0; index < count; index++) {
        const char *line = buildwork_kit_good[changes[index].line];
        CHECK(test, buildwork_kit_is_sound_with(line, ""));
        CHECK_EQ_STR(test, buildwork_kit_is_sound_with(line, changes[index].changes) == want ? "" : changes[index].changes, "");
    }
}

static void t_every_usual_question_is_sound(ctest_t *test) {
    for (size_t line = BUILDWORK_KIT_ASK_EDIT; line <= BUILDWORK_KIT_ASK_PART; line++) {
        CHECK_EQ_STR(test, buildwork_kit_is_sound_with(buildwork_kit_good[line], "") ? "" : buildwork_kit_good[line], "");
    }
}

static void t_a_question_names_its_texts(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_ASK_EDIT, "key=0"}, {BUILDWORK_KIT_ASK_EDIT, "tree=0"}, {BUILDWORK_KIT_ASK_EDIT, "question=0"},
        {BUILDWORK_KIT_ASK_EDIT, "required=0"}, {BUILDWORK_KIT_ASK_LIST, "required=d:n"},
    };
    static const change taken[] = {
        {BUILDWORK_KIT_ASK_EDIT, "work=0"}, {BUILDWORK_KIT_ASK_LANDING, "asker=0"},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_who_asks_says_for_which_workspace_and_night(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_ASK_EDIT, "workspace=0 edit=0 changed=0"}, {BUILDWORK_KIT_ASK_PARENTS, "workspace=0 edit=0"},
        {BUILDWORK_KIT_ASK_LATEST, "workspace=0 edit=0"}, {BUILDWORK_KIT_ASK_DONE, "workspace=0 edit=0"},
        {BUILDWORK_KIT_ASK_PROOF, "workspace=0 edit=0"}, {BUILDWORK_KIT_ASK_BEFORE, "workspace=1010"}, {BUILDWORK_KIT_ASK_LANDING, "workspace=1010"},
        {BUILDWORK_KIT_ASK_NIGHT, "workspace=1010"}, {BUILDWORK_KIT_ASK_DIFFERS, "workspace=1010"}, {BUILDWORK_KIT_ASK_PERSON, "workspace=1010"},
        {BUILDWORK_KIT_ASK_BEFORE, "edit=1"}, {BUILDWORK_KIT_ASK_EDIT, "day=20811"}, {BUILDWORK_KIT_ASK_NIGHT, "day=0"},
        {BUILDWORK_KIT_ASK_DIFFERS, "day=0"}, {BUILDWORK_KIT_ASK_NIGHT, "fresh=0"}, {BUILDWORK_KIT_ASK_DIFFERS, "fresh=0"},
        {BUILDWORK_KIT_ASK_LANDING, "person=7"}, {BUILDWORK_KIT_ASK_PERSON, "why=11"}, {BUILDWORK_KIT_ASK_EDIT, "why=0"},
    };
    static const change taken[] = {
        {BUILDWORK_KIT_ASK_EDIT, "edit=0"}, {BUILDWORK_KIT_ASK_PERSON, "person=0"}, {BUILDWORK_KIT_ASK_PERSON, "fresh=1"},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_who_asks_says_against_what(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_ASK_EDIT, "against=0"}, {BUILDWORK_KIT_ASK_EDIT, "against=899"}, {BUILDWORK_KIT_ASK_PARENTS, "against=0"},
        {BUILDWORK_KIT_ASK_LATEST, "against=900"}, {BUILDWORK_KIT_ASK_DONE, "against=900"}, {BUILDWORK_KIT_ASK_BEFORE, "against=900"},
        {BUILDWORK_KIT_ASK_PROOF, "against=899"}, {BUILDWORK_KIT_ASK_NIGHT, "against=900"}, {BUILDWORK_KIT_ASK_DIFFERS, "against=900"},
        {BUILDWORK_KIT_ASK_LANDING, "kind=2 against=0"}, {BUILDWORK_KIT_ASK_PERSON, "kind=2 use=2 targets=3"},
    };
    static const change taken[] = {
        {BUILDWORK_KIT_ASK_PROOF, "against=0"}, {BUILDWORK_KIT_ASK_LANDING, "against=0"}, {BUILDWORK_KIT_ASK_LANDING, "kind=2"},
        {BUILDWORK_KIT_ASK_PERSON, "against=800"}, {BUILDWORK_KIT_ASK_PERSON, "kind=2 use=2 targets=3 against=800"},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_who_asks_says_what_kind_and_use(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_ASK_EDIT, "kind=2"}, {BUILDWORK_KIT_ASK_PARENTS, "kind=1"}, {BUILDWORK_KIT_ASK_LATEST, "kind=3 targets=0"},
        {BUILDWORK_KIT_ASK_LATEST, "kind=2 use=2"}, {BUILDWORK_KIT_ASK_DONE, "use=1"}, {BUILDWORK_KIT_ASK_DONE, "kind=3 targets=0"},
        {BUILDWORK_KIT_ASK_PROOF, "kind=2"}, {BUILDWORK_KIT_ASK_NIGHT, "kind=1 targets=3"}, {BUILDWORK_KIT_ASK_DIFFERS, "kind=2"},
        {BUILDWORK_KIT_ASK_BEFORE, "kind=3 targets=0"}, {BUILDWORK_KIT_ASK_NIGHT, "use=2"}, {BUILDWORK_KIT_ASK_SINGLE, "use=2"},
        {BUILDWORK_KIT_ASK_LIST, "use=2"}, {BUILDWORK_KIT_ASK_LANDING, "kind=5"}, {BUILDWORK_KIT_ASK_LANDING, "use=3"},
        {BUILDWORK_KIT_ASK_LANDING, "kind=4 use=2 required=0"}, {BUILDWORK_KIT_ASK_LANDING, "kind=0"}, {BUILDWORK_KIT_ASK_LANDING, "use=0"},
        {BUILDWORK_KIT_ASK_LANDING, "modes=0"},
    };
    static const change taken[] = {
        {BUILDWORK_KIT_ASK_LATEST, "kind=2"}, {BUILDWORK_KIT_ASK_BEFORE, "kind=2"}, {BUILDWORK_KIT_ASK_PERSON, "kind=1 targets=3"},
        {BUILDWORK_KIT_ASK_LANDING, "kind=4 use=1 required=0"},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_a_helper_belongs_to_a_question_that_goes_by_a_list(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_ASK_EDIT, "serves=1000"}, {BUILDWORK_KIT_ASK_BEFORE, "serves=0"}, {BUILDWORK_KIT_ASK_PROOF, "serves=0"},
        {BUILDWORK_KIT_ASK_DIFFERS, "serves=0"}, {BUILDWORK_KIT_ASK_LIST, "serves=0"}, {BUILDWORK_KIT_ASK_PART, "serves=0"},
        {BUILDWORK_KIT_ASK_LIST, "asker=d:land"}, {BUILDWORK_KIT_ASK_LIST, "answer_to=5"}, {BUILDWORK_KIT_ASK_LIST, "changed=1"},
        {BUILDWORK_KIT_ASK_PART, "asker=d:land"}, {BUILDWORK_KIT_ASK_PART, "answer_to=5"}, {BUILDWORK_KIT_ASK_PART, "changed=1"},
        {BUILDWORK_KIT_ASK_LIST, "kind=2 required=d:n targets=2"}, {BUILDWORK_KIT_ASK_LIST, "why=2"}, {BUILDWORK_KIT_ASK_LIST, "why=3"},
        {BUILDWORK_KIT_ASK_LIST, "why=1"}, {BUILDWORK_KIT_ASK_LIST, "why=6"}, {BUILDWORK_KIT_ASK_PART, "part=3"}, {BUILDWORK_KIT_ASK_PART, "parts=1"},
        {BUILDWORK_KIT_ASK_EDIT, "parts=2"}, {BUILDWORK_KIT_ASK_PART, "helps=0 serves=0"},
        {BUILDWORK_KIT_ASK_PERSON, "kind=3 use=1 helps=2 serves=5 parts=2 targets=3 answer_to=0"},
    };
    static const change taken[] = {
        {BUILDWORK_KIT_ASK_PART, "part=2"}, {BUILDWORK_KIT_ASK_PART, "part=3 parts=3"},
        {BUILDWORK_KIT_ASK_NIGHT, "kind=4 required=0 helps=1 serves=5"}, {BUILDWORK_KIT_ASK_PERSON, "kind=4 required=0 helps=1 serves=5 answer_to=0"},
        {BUILDWORK_KIT_ASK_PERSON, "kind=3 use=2 helps=2 serves=5 parts=2 targets=3 answer_to=0"},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_targets_count_names_times_modes(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_ASK_EDIT, "targets=0"}, {BUILDWORK_KIT_ASK_EDIT, "targets=3"}, {BUILDWORK_KIT_ASK_PARENTS, "targets=0"},
        {BUILDWORK_KIT_ASK_PART, "targets=0"}, {BUILDWORK_KIT_ASK_PART, "targets=33"}, {BUILDWORK_KIT_ASK_LANDING, "targets=3"},
        {BUILDWORK_KIT_ASK_NIGHT, "targets=3"}, {BUILDWORK_KIT_ASK_LIST, "targets=2"}, {BUILDWORK_KIT_ASK_LANDING, "kind=2 targets=3"},
        {BUILDWORK_KIT_ASK_DIFFERS, "targets=4"},
    };
    static const change taken[] = {
        {BUILDWORK_KIT_ASK_EDIT, "targets=3 modes=4"}, {BUILDWORK_KIT_ASK_EDIT, "targets=3 modes=1"}, {BUILDWORK_KIT_ASK_DIFFERS, "targets=6"},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_a_next_try_names_the_first_one(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_ASK_EDIT, "try=2 question_bytes=0"}, {BUILDWORK_KIT_ASK_EDIT, "first_try=1100 question_bytes=0"},
        {BUILDWORK_KIT_ASK_EDIT, "try=2 first_try=1100"}, {BUILDWORK_KIT_ASK_EDIT, "question_bytes=0"}, {BUILDWORK_KIT_ASK_LIST, "question_bytes=0"},
        {BUILDWORK_KIT_ASK_PROOF, "changed=1"}, {BUILDWORK_KIT_ASK_LANDING, "changed=1"}, {BUILDWORK_KIT_ASK_SINGLE, "not_machines=1"},
        {BUILDWORK_KIT_ASK_SINGLE, "not_machines=5"},
    };
    static const change taken[] = {
        {BUILDWORK_KIT_ASK_EDIT, "try=2 first_try=1100 question_bytes=0"}, {BUILDWORK_KIT_ASK_PART, "question_bytes=0"},
        {BUILDWORK_KIT_ASK_PART, "try=3 first_try=1100 question_bytes=0"}, {BUILDWORK_KIT_ASK_SINGLE, "not_machines=4294967294"},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

CTEST_SUITE("buildwork_read_asked",
            {"every_usual_question_is_sound", t_every_usual_question_is_sound},
            {"a_question_names_its_texts", t_a_question_names_its_texts},
            {"who_asks_says_for_which_workspace_and_night", t_who_asks_says_for_which_workspace_and_night},
            {"who_asks_says_against_what", t_who_asks_says_against_what},
            {"who_asks_says_what_kind_and_use", t_who_asks_says_what_kind_and_use},
            {"a_helper_belongs_to_a_question_that_goes_by_a_list", t_a_helper_belongs_to_a_question_that_goes_by_a_list},
            {"targets_count_names_times_modes", t_targets_count_names_times_modes},
            {"a_next_try_names_the_first_one", t_a_next_try_names_the_first_one})
