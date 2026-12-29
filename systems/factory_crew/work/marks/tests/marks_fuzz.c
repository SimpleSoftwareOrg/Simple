#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_crew/work/marks/tests/marks_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 8, OPS_MOST = 40, MODELS = 3, DIGEST_AT = 14 };

typedef bool (*marks_fuzz_op)(const uint8_t *code);

static const char *const fuzz_models[MODELS] = {"alpha", "beta", "gamma"};
static const char exam_row[] = "exam 1 digest=0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef job=coder "
                               "vendor=anthropic program=claude model=alpha effort=high arm=plain right=7 asked=9 "
                               "seconds=120 tokens=4000 price=9000";

static void require(bool holds) {
    if (!holds) abort();
}

static bool op_seat(const uint8_t *code) {
    uint64_t item = 1u + code[1] % 16u;
    uint8_t job = (1u + code[2] % CREW_JOB_ANSWERER) & UINT8_MAX;
    uint8_t work_class = (1u + code[3] % 2u) & UINT8_MAX;
    return marks_bench_give_seat(item, job, work_class, fuzz_models[code[4] % MODELS]) != 0;
}

static bool op_end(const uint8_t *code) {
    uint64_t run = 1u + code[1] % 20u;
    uint8_t verdict = (1u + code[2] % CREW_ENDED_WITHDRAWN) & UINT8_MAX;
    uint8_t item_end = (1u + code[3] % CREW_ITEM_LIMIT) & UINT8_MAX;
    return marks_bench_end_seat(run, verdict, item_end);
}

static bool op_cost(const uint8_t *code) {
    marks_bench_cost_req req = {.run = 1u + code[1] % 20u, .item = 1u + code[2] % 16u,
                                .list_price = (uint64_t)code[3] * 100u, .share_ppm = (uint32_t)code[4] * 1000u,
                                .known = code[5] & CREW_COST_KNOWN_ALL};
    return marks_bench_cost(&req);
}

static bool op_judge(const uint8_t *code) {
    crew_work_judged event = {.run = 1u + code[1] % 20u, .item = 1u + code[2] % 16u, .judging_run = code[3] % 20u,
                              .findings = code[4] % 12u, .right = code[5] % 12u,
                              .judge = (1u + code[6] % CREW_JUDGE_PERSON) & UINT8_MAX,
                              .result = (1u + code[7] % CREW_MISSED) & UINT8_MAX};
    return marks_bench_judge(&event);
}

static bool op_role(const uint8_t *code) {
    uint64_t made = 0;
    marks_bench_role_req req = {.person = 1u + code[1] % 3u, .exam = code[2] % 8u,
                                .caller = (1u + code[3] % 2u) & UINT8_MAX,
                                .job = (1u + code[4] % CREW_JOB_ANSWERER) & UINT8_MAX,
                                .work_class = (1u + code[5] % 2u) & UINT8_MAX,
                                .rung = code[6] % 4u, .program = CREW_CLAUDE_CODE, .effort = CREW_EFFORT_HIGH,
                                .vendor = CREW_ANTHROPIC, .model = fuzz_models[code[7] % MODELS]};
    (void)marks_bench_ask_role(&req, &made);
    return true;
}

static bool op_flood(const uint8_t *code) {
    static const uint64_t first_item = 1000;
    uint32_t count = SCOREBOOK_PIECES - 8u + code[1] % 16u;
    uint8_t job = (1u + code[2] % CREW_JOB_ANSWERER) & UINT8_MAX;
    for (uint32_t idx = 0; idx < count; idx++) {
        if (marks_bench_give_seat(first_item + idx, job, CREW_PLAIN, fuzz_models[code[3] % MODELS]) == 0) return false;
    }
    return true;
}

static bool op_time(const uint8_t *code) {
    if (code[1] == 255) marks_bench_lose_time();
    if (marks_bench_now() >= 0) marks_bench_pass_days(code[2] % 20u);
    return true;
}

static bool op_exam_bytes(const uint8_t *code) {
    crew_asked asked = {.person = MARKS_BENCH_OWNER, .what = CREW_ASK_EXAM, .caller = CREW_CALLER_PERSON,
                        .text_bytes = OP_BYTES};
    marks_exam_parsed parsed;
    marks_exam_err err;
    uint64_t made = 0;
    (void)marks_parse_exam(code, OP_BYTES, &parsed, &err);
    (void)marks_bench_ask_raw(&asked, code, OP_BYTES, &made);
    return true;
}

static uint32_t change_row(unsigned char *row, uint32_t len, const uint8_t *code) {
    uint32_t place = (code[3] | (uint32_t)code[4] << 8u) % len;
    row[DIGEST_AT] = ('0' + code[1] % 4u) & UINT8_MAX;
    if (code[2] % 4u == 3) return 1u + place % (len - 1u);
    if (code[2] % 4u >= 1) row[place] = code[5];
    if (code[2] % 4u == 2) row[code[6] % len] = code[7];
    return len;
}

static bool broken_row_is_placed(const marks_exam_err *err, uint32_t len) {
    const marks_exam_err *kept = &marks_bench_book()->last_exam_err;
    return marks_bench_count(CREW_KIND_EXAM_DONE) == 0 && err->offset <= len && kept->offset == err->offset &&
           kept->field == err->field && kept->code == err->code;
}

static bool exam_is_kept(const marks_exam_parsed *parsed, uint64_t made) {
    const marks_exam *exam = marks_find_exam(marks_bench_book(), made);
    return exam != NULL && exam->job == parsed->job && exam->program == parsed->program &&
           exam->model_bytes == parsed->model_bytes && memcmp(exam->model, parsed->model, exam->model_bytes) == 0 &&
           memcmp(exam->digest, parsed->digest, CREW_DIGEST_BYTES) == 0;
}

static bool op_exam_row(const uint8_t *code) {
    static unsigned char row[sizeof exam_row];
    marks_exam_parsed parsed;
    marks_exam_err err;
    uint64_t made = 0;
    uint64_t again = 0;
    memcpy(row, exam_row, sizeof row);
    uint32_t len = change_row(row, sizeof row - 1u, code);
    crew_asked asked = {.person = MARKS_BENCH_OWNER, .what = CREW_ASK_EXAM, .caller = CREW_CALLER_PERSON,
                        .text_bytes = len & UINT16_MAX};
    bool whole = marks_parse_exam(row, len, &parsed, &err);
    uint8_t result = marks_bench_ask_raw(&asked, row, len, &made);
    if (!whole) return code[2] % 4u != 0 && result == CREW_BAD_VALUE && broken_row_is_placed(&err, len);
    if (result != CREW_DONE || !exam_is_kept(&parsed, made)) return false;
    return marks_bench_ask_raw(&asked, row, len, &again) == CREW_DONE && again == made &&
           marks_bench_count(CREW_KIND_EXAM_DONE) == 0;
}

static const marks_fuzz_op ops[] = {op_seat, op_seat, op_end, op_cost, op_judge, op_judge, op_role, op_time,
                                    op_exam_bytes, op_exam_row};

static void check_runs(const marks_book *book) {
    for (uint32_t idx = 0; idx < MARKS_RUNS_MOST; idx++) {
        const marks_run *run = &book->runs[idx];
        scorebook_key key = {.job = run->job, .work_class = run->work_class, .model = run->model_num};
        const scorebook_cell *cell = run->run == 0 ? NULL : scorebook_find(book->cells, MARKS_CELLS_MOST, &key);
        uint32_t slot = 0;
        if (run->run == 0 || run->detached != 0) continue;
        require(cell != NULL);
        while (slot < cell->count && cell->pieces[slot].item != run->item) slot++;
        require(slot < cell->count);
    }
}

static void check_invariants(const marks_book *book) {
    for (uint32_t idx = 0; idx < MARKS_ROLES_MOST; idx++) {
        const marks_role *role = &book->roles[idx];
        if (role->used == 0) continue;
        require(role->not_examined == (role->exam == 0 ? 1 : 0));
    }
    for (uint32_t idx = 0; idx < MARKS_CELLS_MOST; idx++) {
        const scorebook_cell *cell = &book->cells[idx];
        for (uint32_t slot = 0; slot < cell->count; slot++) {
            const marks_piece_total *total = &book->totals[idx][slot];
            uint64_t want_price = total->price_high != 0 ? UINT64_MAX : total->price_low;
            uint32_t want_share = total->share_ppm > UINT32_MAX ? UINT32_MAX : (total->share_ppm & UINT32_MAX);
            require(cell->pieces[slot].right <= cell->pieces[slot].findings);
            require(cell->pieces[slot].price == want_price);
            require(cell->pieces[slot].share_ppm == want_share);
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t steps = 0;
    marks_exam_parsed parsed;
    marks_exam_err err;
    if (size > 0) (void)marks_parse_exam(data, (size > CREW_TEXT_MOST + 4 ? CREW_TEXT_MOST + 4 : size) & UINT32_MAX,
                                         &parsed, &err);
    require(marks_bench_open());
    if (size >= OP_BYTES * 4 && data[size - 1] % 4u == 0) {
        require(op_seat(data) && op_judge(data + OP_BYTES) && op_flood(data + size - OP_BYTES));
    }
    for (size_t offset = 0; offset + OP_BYTES <= size && steps < OPS_MOST; offset += OP_BYTES) {
        require(ops[data[offset] % (sizeof ops / sizeof ops[0])](data + offset));
        check_invariants(marks_bench_book());
        steps++;
    }
    check_runs(marks_bench_book());
    require(marks_bench_folds_again());
    return 0;
}
