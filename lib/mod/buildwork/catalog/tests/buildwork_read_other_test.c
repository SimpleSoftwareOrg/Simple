#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/buildwork/catalog/buildwork_read.h"
#include "lib/mod/buildwork/catalog/tests/buildwork_kit.h"

enum { TOLD_WHAT = 5, TOLD_SAID = 10, OUTCOMES = 11 };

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

static void t_who_joins_came_later_and_only_a_newer_edit_has_a_number(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_JOIN, "with=2210"}, {BUILDWORK_KIT_JOIN, "with=2211"}, {BUILDWORK_KIT_CANCEL, "edit=0"},
        {BUILDWORK_KIT_CANCEL, "why=2"},   {BUILDWORK_KIT_CANCEL, "why=7"},
    };
    static const change taken[] = {{BUILDWORK_KIT_JOIN, "with=2209"}, {BUILDWORK_KIT_CANCEL, "why=2 edit=0"}, {BUILDWORK_KIT_CANCEL, "why=7 edit=0"}};
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_what_is_told_fits_what_it_is_about(ctest_t *test) {
    static const uint8_t want[TOLD_WHAT + 1][TOLD_SAID + 1] = {
        [1] = {0, 1, 1, 1, 1, 0, 1, 1, 0, 0, 0},
        [2] = {0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0},
        [3] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0},
        [4] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0},
    };
    for (uint8_t what = 0; what <= TOLD_WHAT; what++) {
        for (uint8_t said = 0; said <= TOLD_SAID; said++) {
            buildwork_told told = {.workspace = 1, .call = 2, .about = 3, .what = what, .said = said};
            CHECK_EQ_I64(test, buildwork_told_sound(&told), want[what][said] != 0);
        }
    }
}

static void t_a_withdrawal_names_a_row_before_itself_and_who_said_it(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_DOUBT, "last=7290"},   {BUILDWORK_KIT_DOUBT, "last=7291"},           {BUILDWORK_KIT_DOUBT, "first=8 last=7"},
        {BUILDWORK_KIT_DOUBT, "engine=0"},    {BUILDWORK_KIT_DOUBT, "image=0"},             {BUILDWORK_KIT_DOUBT, "witness=0"},
        {BUILDWORK_KIT_DOUBT, "night=0"},     {BUILDWORK_KIT_DOUBT, "person=7"},            {BUILDWORK_KIT_DOUBT, "why=2"},
        {BUILDWORK_KIT_DOUBT, "why=2 witness=0 night=0"},                                   {BUILDWORK_KIT_DOUBT, "why=2 witness=0 person=7"},
        {BUILDWORK_KIT_DOUBT, "why=2 night=0 person=7"},
    };
    static const change taken[] = {
        {BUILDWORK_KIT_DOUBT, "first=7 last=7"},
        {BUILDWORK_KIT_DOUBT, "why=2 witness=0 night=0 person=7"},
        {BUILDWORK_KIT_DOUBT, "project=0"},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static bool proofs_are_sound(ctest_t *test, const char *line) {
    static buildwork_kit_record record;
    CHECK(test, buildwork_kit_read(core_str_from_cstr(line), &record));
    return buildwork_kit_is_sound(&record);
}

static void t_a_row_of_a_proof_has_a_tree_when_it_fits(ctest_t *test) {
    static const change refused[] = {{BUILDWORK_KIT_PROOFS, "list=0"}, {BUILDWORK_KIT_PROOFS, "tree=0"}};
    static buildwork_kit_record record;
    buildwork_proof_asked proof;
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    CHECK(test, proofs_are_sound(test, "1 proof_asked list=d:p tree=d:t rows=1 | d:c/p1/x_test/1"));
    CHECK(test, proofs_are_sound(test, "1 proof_asked list=d:p tree=d:t rows=1 | 0/p1/x_test/6"));
    CHECK(test, !proofs_are_sound(test, "1 proof_asked list=d:p tree=d:t rows=1 | 0/p1/x_test/1"));
    CHECK(test, !proofs_are_sound(test, "1 proof_asked list=d:p tree=d:t rows=1 | d:c/p1/x_test/2"));
    CHECK(test, !proofs_are_sound(test, "1 proof_asked list=d:p tree=d:t rows=2 | d:c/p1/x_test/1 , d:c/p1/0/1"));
    CHECK(test, !proofs_are_sound(test, "1 proof_asked list=d:p tree=d:t rows=0 |"));
    CHECK(test, buildwork_kit_read(core_str_from_cstr(buildwork_kit_good[BUILDWORK_KIT_PROOFS]), &record));
    memcpy(&proof, record.bytes, sizeof proof);
    ev_bytes one_row = {.bytes = record.bytes + BUILDWORK_PROOF_ASKED_BYTES, .len = BUILDWORK_PROOF_ROW_BYTES};
    CHECK(test, !buildwork_proof_asked_sound(&proof, one_row));
}

static bool outcome_wanted(const char *want, uint32_t set) {
    bool holds = want[0] != '-';
    for (uint32_t place = 0; place < 3; place++) {
        bool there = (set >> place & 1u) != 0;
        if ((want[place] == 'a' && !there) || (want[place] == 'n' && there)) holds = false;
    }
    return holds;
}

static void t_an_outcome_names_the_answers_it_rests_on(ctest_t *test) {
    static const char *const want[OUTCOMES + 2] = {"---", "aaa", "aan", "aan", "nnn", "aaa", "aan", "een", "nnn", "eaa", "aaa", "nnn", "---"};
    for (uint8_t outcome = 0; outcome < OUTCOMES + 2; outcome++) {
        for (uint32_t set = 0; set < 8; set++) {
            buildwork_proof_answered answered = {.proof = 1, .row = 1, .outcome = outcome};
            answered.answer = set & 1u;
            answered.before = set >> 1 & 1u;
            answered.test = set >> 2 & 1u;
            CHECK_EQ_I64(test, buildwork_proof_answered_sound(&answered), outcome_wanted(want[outcome], set));
        }
    }
}

static void t_a_night_says_what_it_compared(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_SAME, "asked=0 answer=0"},   {BUILDWORK_KIT_SAME, "answer=0"},       {BUILDWORK_KIT_SAME, "compared=0"},
        {BUILDWORK_KIT_SAME, "differs=1"},          {BUILDWORK_KIT_SAME, "repeats=1"},      {BUILDWORK_KIT_SAME, "missed=1"},
        {BUILDWORK_KIT_SAME, "version=0"},          {BUILDWORK_KIT_SAME, "details=d:d"},    {BUILDWORK_KIT_SAME, "result=0"},
        {BUILDWORK_KIT_SAME, "result=6"},           {BUILDWORK_KIT_SAME, "asked=0"},        {BUILDWORK_KIT_DIFFERS, "compared=0"},
        {BUILDWORK_KIT_DIFFERS, "answer=0"},        {BUILDWORK_KIT_DIFFERS, "asked=0 answer=0"}, {BUILDWORK_KIT_DIFFERS, "differs=0"},
        {BUILDWORK_KIT_DIFFERS, "missed=1"},        {BUILDWORK_KIT_DIFFERS, "repeats=0"},   {BUILDWORK_KIT_DIFFERS, "result=3 compared=0"},
        {BUILDWORK_KIT_DIFFERS, "result=3 answer=0"}, {BUILDWORK_KIT_DIFFERS, "result=3 asked=0 answer=0"},
        {BUILDWORK_KIT_DIFFERS, "result=3 differs=0"}, {BUILDWORK_KIT_DIFFERS, "result=3 repeats=0 details=0"},
        {BUILDWORK_KIT_DIFFERS, "result=3 missed=1"}, {BUILDWORK_KIT_NOT_DONE, "missed=0"}, {BUILDWORK_KIT_NOT_DONE, "compared=5"},
        {BUILDWORK_KIT_NOT_DONE, "answer=5"},       {BUILDWORK_KIT_NOT_DONE, "differs=1"},  {BUILDWORK_KIT_NOT_DONE, "repeats=1"},
        {BUILDWORK_KIT_NOT_DONE, "asked=5 version=0"}, {BUILDWORK_KIT_NOTHING, "compared=5"}, {BUILDWORK_KIT_NOTHING, "answer=0"},
        {BUILDWORK_KIT_NOTHING, "asked=0 answer=0"}, {BUILDWORK_KIT_NOTHING, "missed=1"},   {BUILDWORK_KIT_NOTHING, "differs=1"},
        {BUILDWORK_KIT_NOTHING, "repeats=1"},
    };
    static const change taken[] = {
        {BUILDWORK_KIT_SAME, "since=8100"},          {BUILDWORK_KIT_DIFFERS, "repeats=0 details=0"}, {BUILDWORK_KIT_DIFFERS, "result=3 repeats=1"},
        {BUILDWORK_KIT_DIFFERS, "details=0"},        {BUILDWORK_KIT_NOT_DONE, "version=0"},          {BUILDWORK_KIT_NOT_DONE, "asked=5"},
        {BUILDWORK_KIT_NOT_DONE, "asked=5 answer=6"},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_what_came_back_and_what_is_taken_up(ctest_t *test) {
    static const change refused[] = {
        {BUILDWORK_KIT_RETURNED, "answer=0"}, {BUILDWORK_KIT_RETURNED, "own=3199"}, {BUILDWORK_KIT_TAKEN, "list=0"},
        {BUILDWORK_KIT_TAKEN, "round=0"},     {BUILDWORK_KIT_TAKEN, "what=1"},
    };
    static const change taken[] = {
        {BUILDWORK_KIT_RETURNED, "details=0"},
        {BUILDWORK_KIT_RETURNED, "own=3200"},
        {BUILDWORK_KIT_TAKEN, "what=1 round=0"},
    };
    expect_all(test, refused, sizeof refused / sizeof refused[0], false);
    expect_all(test, taken, sizeof taken / sizeof taken[0], true);
}

static void t_a_digest_is_there_when_any_byte_is(ctest_t *test) {
    for (size_t place = 0; place < BUILDWORK_DIGEST_BYTES; place++) {
        buildwork_returned returned = {.asked = 5, .own = 6};
        CHECK(test, !buildwork_returned_sound(&returned));
        returned.answer[place] = 1;
        CHECK(test, buildwork_returned_sound(&returned));
    }
}

CTEST_SUITE("buildwork_read_other",
            {"a_digest_is_there_when_any_byte_is", t_a_digest_is_there_when_any_byte_is},
            {"who_joins_came_later_and_only_a_newer_edit_has_a_number", t_who_joins_came_later_and_only_a_newer_edit_has_a_number},
            {"what_is_told_fits_what_it_is_about", t_what_is_told_fits_what_it_is_about},
            {"a_withdrawal_names_a_row_before_itself_and_who_said_it", t_a_withdrawal_names_a_row_before_itself_and_who_said_it},
            {"a_row_of_a_proof_has_a_tree_when_it_fits", t_a_row_of_a_proof_has_a_tree_when_it_fits},
            {"an_outcome_names_the_answers_it_rests_on", t_an_outcome_names_the_answers_it_rests_on},
            {"a_night_says_what_it_compared", t_a_night_says_what_it_compared},
            {"what_came_back_and_what_is_taken_up", t_what_came_back_and_what_is_taken_up})
