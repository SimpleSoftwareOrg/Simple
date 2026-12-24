#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/placerule/tests/placerule_kit.h"

enum { MACHINES = 3, WORDS = 15, JOB_WORDS = 9 };

typedef struct fuzz_input {
    uint32_t job[JOB_WORDS];
    uint32_t machine[MACHINES][WORDS];
} fuzz_input;

static fuzz_input g_input;
static placerule_machine g_machines[MACHINES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static demand_claim claim_of(const uint32_t *words) {
    return (demand_claim){words[0], words[1], words[2], words[3], words[4], 0};
}

static placerule_job job_of(const uint32_t *words) {
    return (placerule_job){words[0], words[1], words[2], words[3], claim_of(words + 4)};
}

static placerule_machine machine_of(const uint32_t *words) {
    return (placerule_machine){claim_of(words), claim_of(words + 5), words[10], {words[11], words[12]}, 0, words[14], (words[13] & 1u) == 0};
}

static void check_order(const placerule_job *left, const placerule_job *right) {
    require(!placerule_before(left, left));
    if (left->number != right->number) require(placerule_before(left, right) != placerule_before(right, left));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    placerule_question question = {.machines = g_machines, .count = MACHINES};
    placerule_job other;
    memset(&g_input, 0, sizeof g_input);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    question.job = job_of(g_input.job);
    other = job_of(g_input.machine[0]);
    for (uint32_t index = 0; index < MACHINES; index++) {
        g_machines[index] = machine_of(g_input.machine[index]);
        require(placerule_fits(&g_machines[index], &question.job) == kit_plain_fits(&g_machines[index], &question.job));
    }
    require(kit_answer_holds(&question, placerule_least_loaded(&question)));
    check_order(&question.job, &other);
    for (uint32_t index = 0; index < MACHINES; index++) g_machines[index].speed_milli = g_input.machine[0][WORDS - 1];
    require(kit_lowest_share_holds(&question, placerule_least_loaded(&question)));
    return 0;
}
