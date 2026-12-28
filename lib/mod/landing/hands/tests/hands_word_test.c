#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/landing/hands/tests/hands_kit.h"

enum { NEW_PLACE = 1, OLD_PLACE, NO_PLACE };

typedef struct word_row {
    uint8_t result;
    uint8_t place;
    uint8_t said;
    uint8_t refusal;
    uint32_t change;
    const char *why;
} word_row;

static const word_row rows[] = {
    {.result = LANDORDER_MOVED_MOVED, .place = NEW_PLACE, .said = LANDING_SAID_DONE},
    {.result = LANDORDER_MOVED_WAS_DONE, .place = NEW_PLACE, .said = LANDING_SAID_WAS_DONE},
    {.result = LANDORDER_MOVED_NOT_DONE, .place = NO_PLACE, .said = LANDING_SAID_NOT_DONE, .why = "git-lock: a lock of git is in the way"},
    {.result = LANDORDER_MOVED_MOVED_BY_OTHER, .place = OLD_PLACE, .said = LANDING_SAID_MOVED_BY_OTHER},
    {.result = LANDORDER_MOVED_STOP_THE_LINE, .place = OLD_PLACE, .said = LANDING_SAID_STOP_THE_LINE, .why = "somebody else"},
    {.result = LANDORDER_MOVED_NOT_HERE, .place = NO_PLACE, .said = LANDING_SAID_REFUSED, .refusal = LANDING_WONT_NOT_HERE,
     .why = "no commit"},
    {LANDORDER_MOVED_REFUSED, OLD_PLACE, LANDING_SAID_REFUSED, .refusal = LANDING_WONT_ELSEWHERE, .why = "elsewhere: x"},
    {LANDORDER_MOVED_REFUSED, OLD_PLACE, LANDING_SAID_REFUSED, .refusal = LANDING_WONT_NO_PROOF, .why = "no-proof: x"},
    {LANDORDER_MOVED_REFUSED, OLD_PLACE, LANDING_SAID_REFUSED, .refusal = LANDING_WONT_CLEARED_REDS, .why = "cleared-reds: x"},
    {LANDORDER_MOVED_REFUSED, OLD_PLACE, LANDING_SAID_REFUSED, .refusal = LANDING_WONT_NOT_WHAT_WAS_READ, .change = 2,
     .why = "not-what-was-read: change 2.1: another difference"},
    {LANDORDER_MOVED_REFUSED, OLD_PLACE, LANDING_SAID_REFUSED, .refusal = LANDING_WONT_YES_MISSING, .change = 1,
     .why = "yes-missing: change 1.1: nobody read it"},
    {LANDORDER_MOVED_REFUSED, OLD_PLACE, LANDING_SAID_REFUSED, .refusal = LANDING_WONT_YES_MISSING, .why = "yes-missing: change 9.1: x"},
    {LANDORDER_MOVED_REFUSED, OLD_PLACE, LANDING_SAID_REFUSED, .refusal = LANDING_WONT_NOT_THAT_UNDOING, .why = "not-that-undoing: x"},
    {LANDORDER_MOVED_REFUSED, OLD_PLACE, LANDING_SAID_REFUSED, .refusal = LANDING_WONT_COMMIT_LINES, .why = "commit-lines: change x: y"},
    {LANDORDER_MOVED_REFUSED, OLD_PLACE, LANDING_SAID_REFUSED, .refusal = LANDING_WONT_ORDER_TEXT, .why = "order-text: x"},
    {LANDORDER_MOVED_REFUSED, OLD_PLACE, LANDING_SAID_REFUSED, .refusal = LANDING_WONT_JUDGE_ALONE, .why = "judge-alone: x"},
    {.result = LANDORDER_MOVED_REFUSED, .place = OLD_PLACE, .said = LANDING_SAID_NOT_KNOWN, .why = "a-word-of-tomorrow: x"},
    {.result = LANDORDER_MOVED_REFUSED, .place = OLD_PLACE, .said = LANDING_SAID_NOT_KNOWN, .why = "elsewhere"},
    {.result = LANDORDER_MOVED_MOVED, .place = NO_PLACE, .said = LANDING_SAID_NOT_KNOWN},
    {.result = LANDORDER_MOVED_WAS_DONE, .place = NO_PLACE, .said = LANDING_SAID_NOT_KNOWN},
};

static landing_said said_after(const word_row *row) {
    static const char *const places[] = {[NEW_PLACE] = "7117000007070707070707070707070707070707",
                                         [OLD_PLACE] = "3333333333333333333333333333333333333333",
                                         [NO_PLACE] = "0000000000000000000000000000000000000000"};
    uint64_t order = 0;
    landing_said said = {.order = 0};
    landorder_moved moved = {.result = row->result, .commit = core_str_from_cstr(places[row->place]), .landing = row->place == NO_PLACE ? 0 : 5};
    if (row->why != NULL) moved.why = core_str_from_cstr(row->why);
    if (!hands_kit_open() || !hands_kit_move_runs(&order) || !hands_kit_answers(order, hands_kit_moved(order, &moved))) return said;
    (void)hands_kit_out(HANDS_BIND_SAID, 0, &said, sizeof said);
    return said;
}

static void check_row(ctest_t *test, const word_row *row) {
    landing_said said = said_after(row);
    bool known = row->said != LANDING_SAID_NOT_KNOWN;
    bool placed = known && row->place != NO_PLACE;
    CHECK_EQ_U64(test, said.result, row->said);
    CHECK_EQ_U64(test, said.refusal, row->refusal);
    CHECK_EQ_U64(test, said.change, row->change);
    CHECK_EQ_U64(test, said.newest_landing, placed ? 5 : 0);
    CHECK_EQ_U64(test, said.tree[0] != 0, placed && row->place == NEW_PLACE);
    CHECK_EQ_U64(test, said.commit[0] != 0, placed);
    CHECK_EQ_U64(test, hands_kit_order(said.order) == NULL, known);
}

static void t_every_word_has_its_record(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) check_row(test, &rows[index]);
}

static void t_a_refusal_keeps_the_yes(ctest_t *test) {
    CHECK_EQ_U64(test, said_after(&rows[6]).result, LANDING_SAID_REFUSED);
    const hands_change *change = hands_change_of(hands_kit_book(), 1);
    CHECK(test, change != NULL && change->yeses[0].seq != 0);
    CHECK_EQ_U64(test, change->waiting[0].seq, 0);
}

typedef struct doubt_row {
    const char *commit;
    const char *why;
    uint8_t first_try;
    uint8_t said;
} doubt_row;

static const char old_commit[] = "7017000007070707070707070707070707070707";
static const char new_commit[] = "7117000007070707070707070707070707070707";
static const char no_commit[] = "0000000000000000000000000000000000000000";

static const doubt_row doubts[] = {
    {.commit = no_commit, .why = "git: it does not say its version", .first_try = 1, .said = LANDING_SAID_NOT_DONE},
    {.commit = old_commit, .why = "git: it did not move the line", .first_try = 1, .said = LANDING_SAID_NOT_DONE},
    {.commit = new_commit, .why = "git: cannot read a commit of the order", .first_try = 1, .said = LANDING_SAID_NOT_KNOWN},
    {.commit = no_commit, .why = "git: it does not say its version", .said = LANDING_SAID_NOT_KNOWN},
    {.commit = new_commit, .why = "git: cannot read a commit of the order", .said = LANDING_SAID_NOT_KNOWN},
    {.commit = old_commit, .why = "git-lock: a lock of git is in the way", .said = LANDING_SAID_NOT_KNOWN},
    {.commit = old_commit, .why = "git: it did not move the line", .said = LANDING_SAID_NOT_DONE},
};

static bool runs_again(uint64_t order) {
    proc_timed_out over = {.run_id = hands_kit_order(order)->run_id, .request_seq = 1, .wall_time_us = 5, .wall_limit_ms = 5, .signal = 9};
    if (hands_kit_step(HANDS_BIND_TIMED_OUT, &over, sizeof over) != EVTEST_OK || !hands_kit_tick(HANDS_WAIT_LEAST_S)) return false;
    return hands_kit_order(order)->state == HANDS_RUNS && hands_kit_order(order)->tries == 2;
}

static void check_doubt(ctest_t *test, const doubt_row *row) {
    uint64_t order = 0;
    landing_said said;
    landorder_moved moved = {.result = LANDORDER_MOVED_NOT_DONE, .commit = core_str_from_cstr(row->commit), .why = core_str_from_cstr(row->why)};
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_move_runs(&order), true);
    CHECK(test, row->first_try != 0 || runs_again(order));
    CHECK_EQ_U64(test, hands_kit_answers(order, hands_kit_moved(order, &moved)), true);
    CHECK_EQ_U64(test, hands_kit_out(HANDS_BIND_SAID, 0, &said, sizeof said), true);
    CHECK_EQ_U64(test, said.result, row->said);
    CHECK_EQ_U64(test, hands_kit_order(order) == NULL, row->said != LANDING_SAID_NOT_KNOWN);
}

static void t_a_move_that_may_have_happened_is_never_not_done(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof doubts / sizeof doubts[0]; index++) check_doubt(test, &doubts[index]);
}

static void t_no_commit_is_not_the_commit_before(ctest_t *test) {
    landing_said said;
    landorder_moved moved = {.result = LANDORDER_MOVED_NOT_DONE, .commit = core_str_from_cstr(no_commit),
                             .why = core_str_from_cstr("git: it does not say its version")};
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_ready_to_move(), true);
    uint64_t order = hands_kit_opens(&(hands_kit_open_row){.first = 1, .count = 2, .build = 7, .project = 1, .good = 1, .from_nothing = 1});
    CHECK_EQ_U64(test, hands_kit_store(order, IO_STORED_OK) && runs_again(order), true);
    CHECK_EQ_U64(test, hands_kit_answers(order, hands_kit_moved(order, &moved)), true);
    CHECK_EQ_U64(test, hands_kit_out(HANDS_BIND_SAID, 0, &said, sizeof said) && said.result == LANDING_SAID_NOT_KNOWN, true);
}

CTEST_SUITE("hands_word", {"a_move_that_may_have_happened_is_never_not_done", t_a_move_that_may_have_happened_is_never_not_done},
            {"no_commit_is_not_the_commit_before", t_no_commit_is_not_the_commit_before},
            {"every_word_has_its_record", t_every_word_has_its_record}, {"a_refusal_keeps_the_yes", t_a_refusal_keeps_the_yes})
