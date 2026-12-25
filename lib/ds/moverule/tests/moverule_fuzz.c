#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/moverule/tests/moverule_kit.h"

enum { MACHINES = 4, OPEN_BIT = 0, FITS_BIT = 4, SMALL_BIT = 8, SMALL_JOB_BIT = 12, COUNT_BIT = 13, COUNT_MASK = 7, NEAR = 5000, FEW = 3000 };

typedef struct fuzz_input {
    uint64_t input_bytes;
    uint64_t missing[MACHINES];
    uint64_t links[MACHINES];
    uint64_t waits[MACHINES];
    uint32_t speeds[MACHINES];
    uint32_t work_ms;
    uint32_t marks;
} fuzz_input;

static fuzz_input g_input;
static moverule_machine g_machines[MACHINES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool marked(uint32_t place) {
    return (g_input.marks >> place & 1u) != 0;
}

static moverule_machine machine_of(uint32_t index) {
    moverule_machine machine = moverule_kit_machine(g_input.missing[index], g_input.links[index], g_input.waits[index], g_input.speeds[index]);
    machine.open = marked(OPEN_BIT + index);
    machine.fits = marked(FITS_BIT + index);
    if (!marked(SMALL_BIT + index)) return machine;
    machine.missing_bytes %= FEW;
    machine.link_bytes_per_s %= NEAR;
    machine.wait_ms %= NEAR;
    machine.speed_milli %= NEAR;
    return machine;
}

static moverule_job job_of(void) {
    moverule_job job = {g_input.input_bytes, g_input.work_ms};
    if (!marked(SMALL_JOB_BIT)) return job;
    job.input_bytes %= FEW;
    job.work_ms %= NEAR;
    return job;
}

static uint32_t chosen(const moverule_question *question) {
    moverule_answer answer = moverule_place(question);
    moverule_answer plain = moverule_kit_plain(question);
    require(answer.machine == plain.machine);
    require(answer.end_ms == plain.end_ms);
    return answer.machine;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    moverule_question question = {.machines = g_machines};
    uint32_t machine;
    memset(&g_input, 0, sizeof g_input);
    if (size != 0) memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    for (uint32_t index = 0; index < MACHINES; index++) g_machines[index] = machine_of(index);
    question.job = job_of();
    question.count = (g_input.marks >> COUNT_BIT & COUNT_MASK) % (MACHINES + 1);
    machine = chosen(&question);
    if (machine == MOVERULE_NO_MACHINE) return 0;
    require(machine < question.count);
    g_machines[machine].wait_ms = 0;
    require(chosen(&question) == machine);
    return 0;
}
