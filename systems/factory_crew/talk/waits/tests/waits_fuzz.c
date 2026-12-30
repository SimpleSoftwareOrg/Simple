#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "systems/factory_crew/talk/waits/tests/waits_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 8, OPS_MOST = 48, RUNS = 8, KEYS = WAITS_DONE_PER_RUN, ABOUTS = 6, GIVEN = 64, SEEN_MOST = 160 };

typedef struct seen_pair {
    uint64_t run;
    uint64_t key;
} seen_pair;

typedef bool (*fuzz_op)(const uint8_t *code);

static seen_pair ended[SEEN_MOST];
static uint32_t ended_count;

static void require(bool holds) {
    if (!holds) abort();
}

static bool was_ended(uint64_t run, uint64_t key) {
    for (uint32_t index = 0; index < ended_count; index++) {
        if (ended[index].run == run && ended[index].key == key) return true;
    }
    return false;
}

static void record_outputs(void) {
    uint32_t count = waits_bench_count(CREW_KIND_WAIT_OVER);
    for (uint32_t index = 0; index < count; index++) {
        crew_wait_over over = {0};
        require(waits_bench_over_at(index, &over));
        require(over.run != 0 && over.why >= CREW_WAIT_HAPPENED && over.why <= CREW_WAIT_GONE);
        require(!was_ended(over.run, over.key));
        if (ended_count < SEEN_MOST) {
            ended[ended_count] = (seen_pair){.run = over.run, .key = over.key};
            ended_count++;
        }
    }
}

static bool op_ask(const uint8_t *code) {
    crew_wait_asked asked = {.run = 1u + code[1] % RUNS,
                             .key = code[2] % KEYS,
                             .about = code[3] % ABOUTS,
                             .warm_s = (uint32_t)code[4] * 4u,
                             .context_tokens = (uint32_t)code[5] * 100u,
                             .what = (1u + code[6] % 4u) & UINT8_MAX};
    if (!waits_bench_ask(&asked)) return false;
    if (waits_find_slot(waits_bench_book(), asked.run, asked.key) != NULL) return true;
    return waits_key_done(waits_find_run(waits_bench_book(), asked.run), asked.key);
}

static bool op_say(const uint8_t *code) {
    uint64_t seq = 0;
    return waits_bench_say(1u + code[1] % RUNS, code[2] % ABOUTS, &seq);
}

static bool op_give(const uint8_t *code) {
    return waits_bench_give(1u + code[1] % GIVEN, 1u + code[2] % RUNS);
}

static bool op_answer(const uint8_t *code) {
    uint64_t seq = 0;
    return waits_bench_answer(1u + code[1] % ABOUTS, &seq);
}

static bool op_answer_any(const uint8_t *code) {
    crew_talk_answered answered = {.said = 1u + code[1] % ABOUTS,
                                   .author = code[2] % 2u,
                                   .text_bytes = code[3] % 2u,
                                   .by_whom = (1u + code[4] % 4u) & UINT8_MAX,
                                   .choice = code[5] % 5u,
                                   .text_seal = code[6] % 2u};
    uint32_t before = waits_bench_book()->happened_next;
    bool is_empty = answered.choice == 0 && answered.text_bytes == 0;
    if (!waits_bench_answer_raw(&answered, NULL)) return false;
    return !is_empty || waits_bench_book()->happened_next == before;
}

static bool op_tick(const uint8_t *code) {
    if (code[1] == 255) waits_bench_lose_time();
    if (code[1] != 255 && waits_bench_now() == INT64_MIN) waits_bench_set_time(INT64_C(1700000500000000));
    waits_bench_pass((int64_t)code[2] * 4);
    return waits_bench_tick(code[3]);
}

static bool op_restart(const uint8_t *code) {
    (void)code;
    return waits_bench_restart();
}

static const fuzz_op ops[] = {op_ask, op_ask, op_say, op_give, op_answer, op_tick, op_restart, op_answer_any};

static void check_slots(const waits_run *entry) {
    for (uint32_t index = 0; index < WAITS_PER_RUN; index++) {
        const waits_slot *slot = &entry->slots[index];
        bool is_silent = slot->what == CREW_WAIT_FOR_LANDING || slot->what == CREW_WAIT_FOR_LIMIT;
        require(!is_silent || slot->state != WAITS_STATE_RESTING);
    }
}

static void check_book(const waits_book *book) {
    for (uint32_t index = 0; index < WAITS_RUNS; index++) {
        if (book->runs[index].run != 0) require(waits_active_count(&book->runs[index]) <= WAITS_PER_RUN);
        check_slots(&book->runs[index]);
    }
    require(waits_resume_count(book) <= WAITS_RESUMES);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t steps = 0;
    ended_count = 0;
    require(waits_bench_open());
    for (size_t offset = 0; offset + OP_BYTES <= size && steps < OPS_MOST; offset += OP_BYTES) {
        size_t pick = data[offset] % (sizeof ops / sizeof ops[0]);
        require(ops[pick](data + offset));
        record_outputs();
        check_book(waits_bench_book());
        steps++;
    }
    require(waits_bench_folds_again());
    return 0;
}
