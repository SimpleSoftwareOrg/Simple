#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/landing/hands/tests/hands_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 3, OPS_MOST = 48, CHANGES = 5, DRAIN_MOST = 200 };

typedef struct fuzz_question {
    uint64_t order;
    uint32_t answered_at;
    bool is_move;
    bool moved;
} fuzz_question;

typedef struct fuzz_program {
    uint64_t run_id;
    uint64_t order;
    uint32_t project;
    bool hangs;
} fuzz_program;

typedef struct fuzz_world {
    const uint8_t *data;
    size_t size;
    size_t used;
    uint64_t starts;
    uint32_t looks;
    uint32_t question_count;
    fuzz_question questions[OPS_MOST];
    fuzz_program programs[HANDS_PROJECTS];
} fuzz_world;

typedef void (*fuzz_op)(const uint8_t *code);

static fuzz_world world;

static void need(bool fine) {
    if (!fine) abort();
}

static uint32_t change_of(uint8_t code) {
    return 1u + code % CHANGES;
}

static fuzz_question *question_of(uint64_t order) {
    for (uint32_t index = 0; index < world.question_count; index++) {
        if (world.questions[index].order == order) return &world.questions[index];
    }
    abort();
}

static void program_starts(const proc_start_wanted *event) {
    const hands_order *row = hands_kit_order(event->corr_id);
    need(row != NULL && row->project != 0);
    fuzz_program *free_place = NULL;
    for (uint32_t index = 0; index < HANDS_PROJECTS; index++) {
        fuzz_program *program = &world.programs[index];
        need(program->run_id != event->run_id && program->project != row->project);
        if (program->run_id == 0) free_place = program;
    }
    need(free_place != NULL);
    *free_place = (fuzz_program){.run_id = event->run_id, .order = event->corr_id, .project = row->project};
}

static void one_answer(fuzz_question *question) {
    need(question->answered_at == 0 || question->answered_at == world.looks);
    question->answered_at = world.looks;
}

static void look_at_said(const landing_said *event) {
    fuzz_question *question = question_of(event->order);
    bool lands = event->result == LANDING_SAID_DONE || event->result == LANDING_SAID_WAS_DONE;
    need(question->is_move && question->answered_at == 0);
    need(event->result != LANDING_SAID_NOT_DONE || !question->moved);
    need(!lands || question->moved);
    if (event->result != LANDING_SAID_NOT_KNOWN) one_answer(question);
}

static void look_at_run_over(const landing_run_over *event) {
    if (event->how != LANDING_RUN_HANGS) return;
    fuzz_program *program = NULL;
    for (uint32_t index = 0; index < HANDS_PROJECTS; index++) {
        if (world.programs[index].order == event->order) program = &world.programs[index];
    }
    need(program != NULL && event->order != 0 && !program->hangs);
    program->hangs = true;
}

static void look(void) {
    landing_run_over over;
    landing_fitted fitted;
    landing_said said;
    proc_start_wanted start;
    world.looks++;
    for (uint32_t which = 0; hands_kit_out(HANDS_BIND_RUN_OVER, which, &over, sizeof over); which++) look_at_run_over(&over);
    for (uint32_t which = 0; hands_kit_out(HANDS_BIND_FITTED, which, &fitted, sizeof fitted); which++) one_answer(question_of(fitted.wanted));
    for (uint32_t which = 0; hands_kit_out(HANDS_BIND_SAID, which, &said, sizeof said); which++) look_at_said(&said);
    for (uint32_t which = 0; hands_kit_out(HANDS_BIND_START_WANTED, which, &start, sizeof start); which++) program_starts(&start);
}

static void asked(bool is_move) {
    world.questions[world.question_count] = (fuzz_question){.order = hands_kit_seq(), .is_move = is_move};
    world.question_count++;
    look();
}

static uint64_t order_of(uint8_t code) {
    return hands_kit_book()->desk.orders[code % HANDS_ORDERS].order;
}

static fuzz_program *running(uint8_t code) {
    for (uint32_t index = 0; index < HANDS_PROJECTS; index++) {
        fuzz_program *program = &world.programs[(code + index) % HANDS_PROJECTS];
        if (program->run_id != 0) return program;
    }
    return NULL;
}

static void op_offer(const uint8_t *code) {
    uint32_t change = change_of(code[1]);
    need(hands_kit_offer_of(change, 1u + code[2] % 2u, 1u + change % 2u));
}

static void op_yes(const uint8_t *code) {
    static const uint8_t kinds[] = {LANDING_AGREES_READ, LANDING_AGREES_PROTECTED};
    static const uint8_t results[] = {0, LANDING_RESULT_TAKEN, LANDING_RESULT_TAKEN, LANDING_RESULT_REFUSED};
    hands_kit_yes_row yes = {.change = change_of(code[1]), .kind = kinds[code[2] % 2u], .result = results[code[2] / 2u % 4u]};
    if (yes.kind == LANDING_AGREES_READ) yes.run = 1u + code[2] / 8u;
    if (yes.kind == LANDING_AGREES_PROTECTED) yes.person = HANDS_KIT_OWNER;
    need(hands_change_of(hands_kit_book(), yes.change) == NULL || hands_kit_yes(&yes));
}

static void op_want(const uint8_t *code) {
    hands_kit_wish wish = {.first = change_of(code[1]), .count = 1u + code[2] % 3u, .what = 1u + code[2] / 4u % 2u};
    need(hands_kit_want(&wish) != 0);
    asked(false);
}

static void op_opens(const uint8_t *code) {
    hands_kit_keep_answer();
    hands_kit_open_row open = {.first = change_of(code[1]), .count = 1, .build = 1u + code[2] % 3u, .project = 1u + change_of(code[1]) % 2u};
    need(hands_kit_ask(open.project, 1u + code[2] / 4u % 3u) && hands_kit_opens(&open) != 0);
    asked(true);
}

static void op_store(const uint8_t *code) {
    uint64_t order = order_of(code[1]);
    if (order == 0) return;
    need(hands_kit_store(order, code[2] % 8u == 0 ? IO_STORED_OK + 1 : IO_STORED_OK));
    look();
}

static void ends_with(fuzz_program *program, uint16_t bind) {
    fuzz_program gone = *program;
    proc_timed_out over = {.run_id = gone.run_id, .request_seq = 1, .wall_time_us = 5, .wall_limit_ms = 5, .signal = 9};
    proc_unknown unknown = {.run_id = gone.run_id, .request_seq = 1, .reason = 1};
    proc_start_refused refused = {.run_id = gone.run_id, .request_seq = 1, .reason = PROC_REFUSED_EXEC_FAILED};
    memset(program, 0, sizeof *program);
    if (bind == HANDS_BIND_TIMED_OUT) need(hands_kit_step(bind, &over, sizeof over) == EVTEST_OK);
    if (bind == HANDS_BIND_UNKNOWN) need(hands_kit_step(bind, &unknown, sizeof unknown) == EVTEST_OK);
    if (bind == HANDS_BIND_START_REFUSED) need(hands_kit_step(bind, &refused, sizeof refused) == EVTEST_OK);
    if (bind == HANDS_BIND_EXITED) need(hands_kit_ends(gone.order, &(hands_kit_end){.chunks = 1, .term = PROC_TERM_EXITED}));
    look();
}

static void prints(fuzz_program *program, core_str_t text) {
    need(text.len != 0 && hands_kit_prints(program->order, text));
    ends_with(program, HANDS_BIND_EXITED);
}

static core_str_t says_not_done(const fuzz_program *program, bool sees_the_line) {
    bool moved = question_of(program->order)->moved;
    const char *line = moved ? "7117000007070707070707070707070707070707" : "7017000007070707070707070707070707070707";
    landorder_moved said = {.result = LANDORDER_MOVED_NOT_DONE, .why = core_str_from_cstr("git: silent"),
                            .commit = core_str_from_cstr(sees_the_line ? line : "0000000000000000000000000000000000000000")};
    return hands_kit_moved(program->order, &said);
}

static void answers_whole(fuzz_program *program) {
    fuzz_question *question = question_of(program->order);
    question->moved = question->is_move;
    prints(program, question->is_move ? hands_kit_lands(program->order) : hands_kit_fits(program->order));
}

static void op_answers(const uint8_t *code) {
    fuzz_program *program = running(code[1]);
    if (program == NULL) return;
    if (question_of(program->order)->is_move && code[2] % 4u != 0) prints(program, says_not_done(program, code[2] % 4u == 1));
    else answers_whole(program);
}

static void op_breaks_off(const uint8_t *code) {
    static const uint16_t ways[] = {HANDS_BIND_TIMED_OUT, HANDS_BIND_UNKNOWN, HANDS_BIND_START_REFUSED};
    fuzz_program *program = running(code[1]);
    if (program == NULL) return;
    uint16_t way = ways[code[2] % 3u];
    fuzz_question *question = question_of(program->order);
    if (way != HANDS_BIND_START_REFUSED && question->is_move && code[2] / 4u % 2u != 0) question->moved = true;
    ends_with(program, way);
}

static void op_prints_anything(const uint8_t *code) {
    fuzz_program *program = running(code[1]);
    size_t most = world.size - world.used;
    size_t bytes = most < code[2] ? most : code[2];
    if (program == NULL || bytes == 0) return;
    question_of(program->order)->moved = question_of(program->order)->is_move;
    core_str_t text = {(const char *)world.data + world.used, bytes};
    world.used += bytes;
    prints(program, text);
}

static void op_time(const uint8_t *code) {
    static const uint32_t seconds[] = {1, 10, 300, HANDS_KIT_LONG_S};
    need(hands_kit_tick(seconds[code[1] % 4u]));
    look();
}

static void op_clock(const uint8_t *code) {
    static const int32_t jumps[] = {-1, -3, -700, -100000, 3, 700, 100000, 0};
    hands_kit_clock(jumps[code[1] % 8u]);
    hands_kit_clock_known(code[2] % 4u != 0);
    need(hands_kit_tick(1));
    look();
}

static void starts_again(uint8_t moved, uint32_t without) {
    for (uint32_t index = 0; index < HANDS_PROJECTS; index++) {
        const fuzz_program *program = &world.programs[index];
        if (program->run_id == 0 || (moved >> index % 8u & 1u) == 0) continue;
        fuzz_question *question = question_of(program->order);
        question->moved = question->is_move;
    }
    memset(world.programs, 0, sizeof world.programs);
    world.starts++;
    need(hands_kit_start_without(world.starts, without));
    look();
}

static void op_start(const uint8_t *code) {
    if (code[1] % 4u == 0) starts_again(code[2], code[1] / 4u % 3u);
}

static const fuzz_op ops[] = {op_offer, op_offer, op_yes, op_yes, op_want, op_want, op_opens, op_opens, op_store, op_store, op_store,
                              op_answers, op_answers, op_breaks_off, op_breaks_off, op_prints_anything, op_time, op_time, op_clock, op_start};

static void every_program_answers(void) {
    fuzz_program *program = running(0);
    for (uint32_t count = 0; program != NULL && count < DRAIN_MOST; count++) {
        answers_whole(program);
        program = running(0);
    }
}

static bool desk_is_busy(void) {
    const hands_desk *desk = &hands_kit_book()->desk;
    for (uint32_t index = 0; index < HANDS_ORDERS; index++) {
        if (desk->orders[index].state != HANDS_FREE) return true;
    }
    for (uint32_t index = 0; index < HANDS_LATE; index++) {
        if (desk->late[index].order != 0) return true;
    }
    return false;
}

static void everybody_gets_an_answer(void) {
    hands_kit_clock_known(true);
    starts_again(0, 0);
    for (uint32_t count = 0; count < DRAIN_MOST && desk_is_busy(); count++) {
        every_program_answers();
        need(hands_kit_tick(HANDS_WAIT_MOST_S));
        look();
    }
    every_program_answers();
    for (uint32_t index = 0; index < world.question_count; index++) need(world.questions[index].answered_at != 0);
    need(!desk_is_busy());
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&world, 0, sizeof world);
    world.data = data;
    world.size = size;
    world.starts = 1;
    need(hands_kit_open());
    for (uint32_t steps = 0; steps < OPS_MOST && size - world.used >= OP_BYTES; steps++) {
        const uint8_t *code = data + world.used;
        world.used += OP_BYTES;
        ops[code[0] % (sizeof ops / sizeof ops[0])](code);
    }
    everybody_gets_an_answer();
    need(hands_kit_folds_again());
    return 0;
}
