#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/landing/hands/tests/hands_kit.h"

typedef enum { WHOLE = 1, NOTHING, HALF, TWICE, ANOTHER_ORDER, ANOTHER_LENGTH } end_output;

typedef enum { EXITS = 1, KILLED, TIMED_OUT, UNKNOWN, REFUSED } end_way;

typedef struct end_row {
    const char *name;
    hands_kit_end end;
    uint8_t way;
    uint8_t output;
    uint8_t how;
    uint8_t cut;
    uint8_t known;
} end_row;

static const end_row rows[] = {
    {.name = "a whole output", .way = EXITS, .output = WHOLE, .end = {0, 1, PROC_TERM_EXITED, 0}, .how = LANDING_RUN_ENDED, .known = 1},
    {.name = "a whole output and a code", .way = EXITS, .output = WHOLE, .end = {3, 1, PROC_TERM_EXITED, 0}, .how = LANDING_RUN_ENDED, .known = 1},
    {.name = "a code without output", .way = EXITS, .output = NOTHING, .end = {1, 0, PROC_TERM_EXITED, 0}, .how = LANDING_RUN_ENDED},
    {.name = "no output", .way = EXITS, .output = NOTHING, .end = {0, 0, PROC_TERM_EXITED, 0}, .how = LANDING_RUN_ENDED},
    {.name = "half an output", .way = EXITS, .output = HALF, .end = {0, 1, PROC_TERM_EXITED, 0}, .how = LANDING_RUN_ENDED},
    {.name = "another order", .way = EXITS, .output = ANOTHER_ORDER, .end = {0, 1, PROC_TERM_EXITED, 0}, .how = LANDING_RUN_ENDED},
    {.name = "another length", .way = EXITS, .output = ANOTHER_LENGTH, .end = {0, 1, PROC_TERM_EXITED, 0}, .how = LANDING_RUN_ENDED},
    {.name = "two pieces", .way = EXITS, .output = TWICE, .end = {0, 2, PROC_TERM_EXITED, 0}, .how = LANDING_RUN_ENDED, .cut = 1},
    {.name = "a piece not seen", .way = EXITS, .output = WHOLE, .end = {0, 2, PROC_TERM_EXITED, 0}, .how = LANDING_RUN_ENDED, .cut = 1},
    {.name = "an output cut", .way = EXITS, .output = WHOLE, .end = {0, 1, PROC_TERM_EXITED, PROC_CUT_STDOUT}, .how = LANDING_RUN_ENDED, .cut = 1},
    {.name = "an output lost", .way = EXITS, .output = WHOLE, .end = {0, 1, PROC_TERM_EXITED, PROC_LOST_STDOUT}, .how = LANDING_RUN_ENDED, .cut = 1},
    {.name = "errors cut", .way = EXITS, .output = WHOLE, .end = {0, 1, PROC_TERM_EXITED, PROC_CUT_STDERR | PROC_LOST_STDERR},
     .how = LANDING_RUN_ENDED, .known = 1},
    {.name = "a signal", .way = EXITS, .output = WHOLE, .end = {0, 1, PROC_TERM_SIGNALED, 0}, .how = LANDING_RUN_SIGNAL},
    {.name = "killed", .way = KILLED, .output = WHOLE, .end = {.chunks = 1}, .how = LANDING_RUN_SIGNAL},
    {.name = "out of time", .way = TIMED_OUT, .output = WHOLE, .end = {.chunks = 1}, .how = LANDING_RUN_TIME_OVER},
    {.name = "nobody knows", .way = UNKNOWN, .output = NOTHING, .how = LANDING_RUN_NOT_KNOWN, .cut = 1},
    {.name = "not started", .way = REFUSED, .output = NOTHING, .how = LANDING_RUN_NOT_STARTED},
};

static bool ends(uint64_t order, const end_row *row) {
    uint64_t run_id = hands_kit_order(order)->run_id;
    proc_killed killed = {.run_id = run_id, .request_seq = 1, .wall_time_us = 5, .stdout_chunks = row->end.chunks, .signal = 9, .reason = 1};
    proc_timed_out over = {.run_id = run_id, .request_seq = 1, .wall_time_us = 5, .stdout_chunks = row->end.chunks, .wall_limit_ms = 5, .signal = 9};
    proc_unknown unknown = {.run_id = run_id, .request_seq = 1, .reason = 1};
    proc_start_refused refused = {.run_id = run_id, .request_seq = 1, .reason = PROC_REFUSED_EXEC_FAILED};
    if (row->way == KILLED) return hands_kit_step(HANDS_BIND_KILLED, &killed, sizeof killed) == EVTEST_OK;
    if (row->way == TIMED_OUT) return hands_kit_step(HANDS_BIND_TIMED_OUT, &over, sizeof over) == EVTEST_OK;
    if (row->way == UNKNOWN) return hands_kit_step(HANDS_BIND_UNKNOWN, &unknown, sizeof unknown) == EVTEST_OK;
    if (row->way == REFUSED) return hands_kit_step(HANDS_BIND_START_REFUSED, &refused, sizeof refused) == EVTEST_OK;
    return hands_kit_ends(order, &row->end);
}

static core_str_t for_another_order(uint64_t order, bool moves) {
    static landorder_fitted fit;
    static const char other[] = "00000000000000000000000000000000000000000000000000000000000000aa";
    landorder_moved moved = {.order = core_str_from_cstr(other), .result = LANDORDER_MOVED_NOT_DONE,
                             .commit = core_str_from_cstr("0000000000000000000000000000000000000000")};
    fit.order = core_str_from_cstr(other);
    fit.result = LANDORDER_FITTED_NOT_HERE;
    return moves ? hands_kit_moved(order, &moved) : hands_kit_fitted(order, &fit);
}

static bool prints(uint64_t order, uint8_t output, bool moves) {
    if (output == NOTHING) return true;
    core_str_t text = moves ? hands_kit_lands(order) : hands_kit_fits(order);
    if (output == HALF) text.len /= 2;
    if (output == TWICE && !hands_kit_prints(order, text)) return false;
    if (output == ANOTHER_ORDER) text = for_another_order(order, moves);
    uint32_t length = text.len & UINT32_MAX;
    if (output == ANOTHER_LENGTH) length++;
    return length != 0 && hands_kit_prints_as(order, text, length);
}

static bool cell(ctest_t *test, const end_row *row, bool moves, uint64_t *order) {
    landing_run_over over;
    bool runs = hands_kit_open() && (moves ? hands_kit_move_runs(order) : hands_kit_fit_runs(1, order));
    bool fine = runs && prints(*order, row->output, moves) && ends(*order, row);
    fine = fine && hands_kit_out(HANDS_BIND_RUN_OVER, 0, &over, sizeof over) && hands_kit_count(HANDS_BIND_RUN_OVER) == 1;
    CHECK_EQ_U64(test, fine, true);
    if (!fine) return false;
    CHECK_EQ_U64(test, over.how, row->how);
    CHECK_EQ_U64(test, over.cut, row->cut);
    CHECK_EQ_U64(test, over.exit_code, row->how == LANDING_RUN_ENDED ? row->end.code & UINT8_MAX : 0);
    return over.how == row->how && over.cut == row->cut;
}

static void t_every_end_of_a_fit(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        uint64_t order = 0;
        landing_fitted event;
        bool fine = cell(test, &rows[index], false, &order);
        CHECK(test, hands_kit_out(HANDS_BIND_FITTED, 0, &event, sizeof event) && hands_kit_count(HANDS_BIND_FITTED) == 1);
        CHECK_EQ_U64(test, event.result, rows[index].known != 0 ? LANDING_FITTED_FITS : LANDING_FITTED_NOT_KNOWN);
        CHECK(test, event.change == 1 && event.wanted == order && hands_kit_order(order) == NULL);
        if (!fine || event.wanted != order) (void)fprintf(stderr, "the fit with %s\n", rows[index].name);
    }
}

static uint8_t said_of(const end_row *row) {
    if (row->way == REFUSED) return LANDING_SAID_NOT_DONE;
    return row->known != 0 ? LANDING_SAID_DONE : LANDING_SAID_NOT_KNOWN;
}

static void t_every_end_of_a_move(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        uint64_t order = 0;
        landing_said event;
        bool fine = cell(test, &rows[index], true, &order);
        CHECK(test, hands_kit_out(HANDS_BIND_SAID, 0, &event, sizeof event) && hands_kit_count(HANDS_BIND_SAID) == 1);
        CHECK_EQ_U64(test, event.result, said_of(&rows[index]));
        CHECK_EQ_U64(test, event.exit_code, rows[index].known != 0 ? rows[index].end.code & UINT8_MAX : 0);
        CHECK_EQ_U64(test, hands_kit_order(order) == NULL, event.result != LANDING_SAID_NOT_KNOWN);
        if (!fine || event.result != said_of(&rows[index])) (void)fprintf(stderr, "the move with %s\n", rows[index].name);
    }
}

static void t_a_refusal_with_a_code(ctest_t *test) {
    uint64_t order = 0;
    landing_said said;
    landorder_moved moved = {.result = LANDORDER_MOVED_REFUSED, .landing = 1,
                             .commit = core_str_from_cstr("3333333333333333333333333333333333333333"),
                             .why = core_str_from_cstr("no-proof: the answer is red")};
    CHECK(test, hands_kit_open() && hands_kit_move_runs(&order) && hands_kit_prints(order, hands_kit_moved(order, &moved)));
    CHECK(test, hands_kit_ends(order, &(hands_kit_end){.code = 1, .chunks = 1, .term = PROC_TERM_EXITED}));
    CHECK(test, hands_kit_out(HANDS_BIND_SAID, 0, &said, sizeof said));
    CHECK(test, said.result == LANDING_SAID_REFUSED && said.refusal == LANDING_WONT_NO_PROOF && said.exit_code == 1 && said.output_bytes != 0);
}

static void t_the_end_twice_counts_once(ctest_t *test) {
    uint64_t order = 0;
    CHECK(test, hands_kit_open() && hands_kit_move_runs(&order));
    proc_exited event = {.run_id = hands_kit_order(order)->run_id, .request_seq = 1, .stdout_chunks = 1, .term_kind = PROC_TERM_EXITED};
    CHECK(test, hands_kit_answers(order, hands_kit_lands(order)) && hands_kit_count(HANDS_BIND_SAID) == 1);
    CHECK_EQ_U64(test, hands_kit_step(HANDS_BIND_EXITED, &event, sizeof event), EVTEST_OK);
    CHECK(test, hands_kit_count(HANDS_BIND_RUN_OVER) == 0 && hands_kit_count(HANDS_BIND_SAID) == 0);
}

static void t_an_end_from_before_the_second_try(ctest_t *test) {
    uint64_t order = 0;
    CHECK_EQ_U64(test, hands_kit_open(), true);
    CHECK_EQ_U64(test, hands_kit_move_runs(&order), true);
    proc_exited event = {.run_id = hands_kit_order(order)->run_id, .request_seq = 1, .stdout_chunks = 1, .term_kind = PROC_TERM_EXITED};
    CHECK_EQ_U64(test, ends(order, &rows[14]), true);
    CHECK_EQ_U64(test, hands_kit_tick(HANDS_WAIT_LEAST_S), true);
    CHECK_EQ_U64(test, hands_kit_order(order)->state, HANDS_RUNS);
    CHECK_EQ_U64(test, hands_kit_order(order)->tries, 2);
    CHECK_EQ_U64(test, hands_kit_order(order)->run_id, event.run_id + 1);
    CHECK_EQ_U64(test, hands_kit_step(HANDS_BIND_EXITED, &event, sizeof event), EVTEST_OK);
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_RUN_OVER), 0);
    CHECK_EQ_U64(test, hands_kit_order(order)->state, HANDS_RUNS);
    CHECK_EQ_U64(test, hands_kit_answers(order, hands_kit_lands(order)), true);
    CHECK_EQ_U64(test, hands_kit_count(HANDS_BIND_SAID), 1);
}

static void t_a_second_try_that_did_not_start(ctest_t *test) {
    uint64_t order = 0;
    landing_said said;
    CHECK(test, hands_kit_open() && hands_kit_move_runs(&order) && ends(order, &rows[14]) && hands_kit_tick(HANDS_WAIT_LEAST_S));
    CHECK(test, ends(order, &rows[15]) && hands_kit_out(HANDS_BIND_SAID, 0, &said, sizeof said));
    CHECK(test, said.result == LANDING_SAID_NOT_KNOWN && said.try == 2 && hands_kit_order(order) != NULL);
}

static void t_a_record_before_the_run(ctest_t *test) {
    CHECK_EQ_U64(test, hands_kit_open() && hands_kit_ready_to_move(), true);
    landing_run_over event = {.order = hands_kit_two_open(), .try = 1, .how = LANDING_RUN_NOT_KNOWN, .cut = 1, .order_digest = {1}};
    CHECK_EQ_U64(test, hands_kit_step(HANDS_BIND_RUN_OVER, &event, sizeof event), EVTEST_OK);
    CHECK(test, hands_kit_count(HANDS_BIND_SAID) == 0 && hands_kit_order(event.order)->state == HANDS_IS_WRITTEN);
}

static void t_the_program_of_somebody_else(ctest_t *test) {
    uint64_t order = 0;
    CHECK(test, hands_kit_open() && hands_kit_move_runs(&order));
    proc_exited event = {.run_id = 77, .request_seq = 1, .term_kind = PROC_TERM_EXITED};
    CHECK_EQ_U64(test, hands_kit_step(HANDS_BIND_EXITED, &event, sizeof event), EVTEST_OK);
    CHECK(test, hands_kit_count(HANDS_BIND_RUN_OVER) == 0 && hands_kit_order(order)->state == HANDS_RUNS);
}

CTEST_SUITE("hands_end", {"every_end_of_a_fit", t_every_end_of_a_fit}, {"every_end_of_a_move", t_every_end_of_a_move},
            {"a_whole_refusal_with_a_code_is_a_refusal", t_a_refusal_with_a_code}, {"the_end_twice_counts_once", t_the_end_twice_counts_once},
            {"an_end_from_before_the_second_try", t_an_end_from_before_the_second_try},
            {"a_second_try_that_did_not_start_is_not_known", t_a_second_try_that_did_not_start},
            {"a_record_before_the_run_changes_nothing", t_a_record_before_the_run},
            {"the_program_of_somebody_else", t_the_program_of_somebody_else})
