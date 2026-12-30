#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/nodework/nodebook/tests/nodebook_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 4, OPS_MOST = 64, OP_KINDS = 8, KEYS = 16, NODES = 3, REFOLD_EVERY = 16, ENTRY_KINDS = 5, REASONS = 4 };

typedef evtest_rc (*fuzz_op)(const uint8_t *code);

static uint64_t keys[KEYS];
static uint32_t key_count;
static uint64_t jobs[KEYS];
static uint32_t job_count;

static void require(bool holds) {
    if (!holds) abort();
}

static uint16_t node_of(uint8_t code) {
    return (uint16_t)(code % NODES);
}

static uint64_t key_of(uint8_t code) {
    uint64_t key = keys[code % KEYS];
    return key == 0 || code >= UINT8_MAX - KEYS ? BENCH_UNKNOWN_KEY + (uint64_t)code : key;
}

static evtest_rc op_want(const uint8_t *code) {
    (void)code;
    jobs[job_count % KEYS] = bench_want_job();
    return jobs[job_count++ % KEYS] != 0 ? EVTEST_OK : EVTEST_ARG;
}

static evtest_rc op_place(const uint8_t *code) {
    uint64_t job = jobs[code[1] % KEYS];
    uint64_t key = bench_place(job == 0 ? BENCH_UNKNOWN_KEY : job, node_of(code[2]));
    keys[key_count++ % KEYS] = key;
    return key != 0 ? EVTEST_OK : EVTEST_ARG;
}

static void list_entry(uint8_t code, uint8_t detail) {
    nodework_seen *seen = bench_list(key_of(code), (uint8_t)(NODEWORK_ACCEPTED + detail % NODEWORK_ENDED));
    uint8_t special = (uint8_t)(detail / NODEWORK_ENDED % ENTRY_KINDS);
    if (seen->phase == NODEWORK_ENDED) seen->cause = detail >> 5u;
    if (special == 1u) memset(seen->spec_digest, 1, sizeof seen->spec_digest);
    if (special == 2u) memset(seen->spec_digest, BENCH_DIGEST_FILL, sizeof seen->spec_digest);
    if (special == 3u && (detail & 1u) != 0) seen->key.epoch++;
}

static evtest_rc op_report(const uint8_t *code) {
    bench_list_clear();
    for (uint32_t index = 0; index < code[2] % 5u; index++) {
        list_entry((uint8_t)(code[1] / NODES + index), (uint8_t)(code[3] + index * 67u));
    }
    return bench_report(node_of(code[1]));
}

static evtest_rc op_refuse(const uint8_t *code) {
    return nodebook_bench_refuse(key_of(code[1]), node_of(code[3]), (uint8_t)(code[2] % REASONS + NODEWORK_NO_ROOM));
}

static evtest_rc op_change(const uint8_t *code) {
    nodework_node_changed changed = {.node = node_of(code[1]), .health = (uint8_t)(code[2] % 3u + NODEWORK_HEALTHY)};
    return nodebook_bench_step(BENCH_NODE_CHANGED, &changed, sizeof changed);
}

static evtest_rc op_start(const uint8_t *code) {
    (void)code;
    return nodebook_bench_start();
}

static const fuzz_op ops[OP_KINDS] = {op_want, op_place, op_place, op_report, op_report, op_refuse, op_change, op_start};

static void check_jobs(const nodebook_state *book) {
    for (uint32_t index = 0; index < NODEBOOK_JOBS; index++) {
        const nodebook_job *job = &book->jobs[index];
        uint32_t rows = 0;
        uint32_t open = 0;
        if (job->phase == NODEBOOK_JOB_FREE) continue;
        for (uint32_t place = 0; place < NODEBOOK_TRIES; place++) {
            const nodebook_try *row = &book->tries[place];
            if (row->phase == NODEBOOK_FREE || row->job != job->number) continue;
            rows++;
            if (nodebook_try_open(row)) open++;
            if (job->phase == NODEBOOK_JOB_FINISHED) require(row->phase != NODEBOOK_ORDERED && row->phase != NODEBOOK_STARTED);
        }
        require(open <= NODEBOOK_OPEN_MOST);
        require(job->phase == NODEBOOK_JOB_OPEN ? job->failures < NODEBOOK_FAILURES_MOST : rows > 0);
    }
}

static void check_tries(const nodebook_state *book) {
    for (uint16_t node = 0; node < NODES; node++) require(nodebook_places_used(book, node) <= NODEWORK_TRIES_MOST);
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        const nodebook_try *row = &book->tries[index];
        if (row->phase != NODEBOOK_FREE) require(nodebook_find_job(book, row->job) != NULL);
    }
}

static void check_orders(void) {
    nodework_want want;
    nodework_ended ended;
    for (uint32_t which = 0; bench_output(BENCH_WANT, which, &want, sizeof want); which++) {
        const nodebook_try *row = nodebook_find_try(nodebook_bench_book(), &want.key);
        bool here = row != NULL && row->node == want.node;
        if (want.verb == NODEWORK_RUN) require(here && row->phase == NODEBOOK_ORDERED);
        if (want.verb == NODEWORK_FORGET && here) require(row->phase == NODEBOOK_CLOSED);
    }
    for (uint32_t which = 0; bench_output(BENCH_ENDED, which, &ended, sizeof ended); which++) {
        require(bench_phase(ended.key.seq) == NODEBOOK_CLOSED);
    }
}

static void check_refold(void) {
    static nodebook_state before;
    before = *nodebook_bench_book();
    require(evtest_kit_refold(nodebook_bench_kit()) == EVTEST_OK);
    require(memcmp(&before, nodebook_bench_book(), sizeof before) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t count = 0;
    memset(keys, 0, sizeof keys);
    memset(jobs, 0, sizeof jobs);
    key_count = 0;
    job_count = 0;
    require(nodebook_bench_open());
    for (size_t offset = 0; offset + OP_BYTES <= size && count < OPS_MOST; offset += OP_BYTES) {
        require(ops[data[offset] % OP_KINDS](data + offset) == EVTEST_OK);
        check_jobs(nodebook_bench_book());
        check_tries(nodebook_bench_book());
        check_orders();
        count++;
    }
    if (count % REFOLD_EVERY == 1u) check_refold();
    return 0;
}
