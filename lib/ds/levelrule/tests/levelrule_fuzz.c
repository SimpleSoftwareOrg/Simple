#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/levelrule/levelrule.h"

enum { JOBS = 3, WORDS = 3, FIGURES = 5, LEVELS = 5, HIGH = 2, USUAL = 3, SHARED = 8 };

typedef struct fuzz_input {
    uint32_t job[JOBS][WORDS];
    uint32_t weights[JOBS];
} fuzz_input;

static fuzz_input g_input;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool lighter(const void *context, uint32_t left, uint32_t right) {
    const uint32_t *weights = context;
    return weights[left] < weights[right];
}

static levelrule_job job_of(uint32_t number) {
    const uint32_t *words = g_input.job[number];
    return (levelrule_job){(levelrule_level)(words[0] % (LEVELS + 1)), words[1] % SHARED, words[2], number};
}

static uint32_t plain_level(const levelrule_job *job) {
    uint32_t level = job->level == 0 || job->level == LEVELS ? USUAL : job->level;
    for (uint64_t next = 14400000; next <= job->wait_ms && level > HIGH; next += 14400000) level--;
    return level;
}

static bool plain_before(const levelrule_job *left, const levelrule_job *right) {
    uint32_t one[FIGURES] = {plain_level(left), left->place == 0, left->place, g_input.weights[left->number], left->number};
    uint32_t two[FIGURES] = {plain_level(right), right->place == 0, right->place, g_input.weights[right->number], right->number};
    for (uint32_t index = 0; index < FIGURES; index++) {
        if (one[index] != two[index]) return one[index] < two[index];
    }
    return false;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    levelrule_order own = {lighter, g_input.weights};
    memset(&g_input, 0, sizeof g_input);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    for (uint32_t index = 0; index < JOBS; index++) g_input.weights[index] %= SHARED;
    for (uint32_t left = 0; left < JOBS; left++) {
        levelrule_job first = job_of(left);
        for (uint32_t right = 0; right < JOBS; right++) {
            levelrule_job second = job_of(right);
            require(levelrule_before(&first, &second, &own) == plain_before(&first, &second));
        }
    }
    return 0;
}
