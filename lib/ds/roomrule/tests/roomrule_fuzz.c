#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/roomrule/tests/roomrule_kit.h"

enum { JOBS = 3, SAMPLES = 8, WAITS = 300, GAP_MS = 20000 };

typedef struct fuzz_input {
    demand_claim size;
    demand_claim others;
    roomrule_limits limits;
    uint32_t memory_wait_milli;
    roomrule_start start;
    roomrule_job jobs[JOBS];
    uint32_t waits[SAMPLES];
    uint32_t gaps[SAMPLES];
    uint32_t marks;
} fuzz_input;

static fuzz_input g_input;
static roomrule_sample g_samples[SAMPLES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void clear_marks(void) {
    if ((g_input.marks & 1u) != 0) return;
    g_input.size.unknown = 0;
    g_input.others.unknown = 0;
    for (uint32_t index = 0; index < JOBS; index++) {
        g_input.jobs[index].booked.unknown = 0;
        g_input.jobs[index].used.unknown = 0;
    }
}

static roomrule_brake brake_of_samples(void) {
    roomrule_brake brake = {0};
    uint64_t now_ms = 0;
    for (uint32_t index = 0; index < SAMPLES; index++) {
        uint32_t wait = g_input.waits[index];
        now_ms += g_input.gaps[index] % GAP_MS;
        g_samples[index] = (roomrule_sample){now_ms, wait == DEMAND_UNKNOWN ? wait : wait % WAITS};
        brake = roomrule_brake_next(brake, g_samples[index].disk_wait_milli, now_ms);
        require(brake.closed == roomrule_plain_closed(g_samples, index + 1));
    }
    return brake;
}

static void check_filled(roomrule_machine *machine, const demand_claim *room) {
    static roomrule_job jobs[JOBS + 1];
    if (room->memory_kib == 0 || room->space_kib == 0) return;
    memcpy(jobs, g_input.jobs, sizeof g_input.jobs);
    jobs[JOBS] = (roomrule_job){.booked = *room};
    machine->jobs = jobs;
    machine->count = JOBS + 1;
    require(roomrule_plain_limits_hold(machine));
    require(roomrule_room(machine).room.memory_kib == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    roomrule_machine machine = {.jobs = g_input.jobs, .count = JOBS};
    roomrule_answer answer;
    memset(&g_input, 0, sizeof g_input);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    clear_marks();
    machine.size = g_input.size;
    machine.others = g_input.others;
    machine.limits = g_input.limits;
    machine.memory_wait_milli = g_input.memory_wait_milli;
    machine.brake = brake_of_samples();
    machine.disk_wait_milli = g_samples[SAMPLES - 1].disk_wait_milli;
    machine.now_ms = g_samples[SAMPLES - 1].at_ms;
    answer = roomrule_room(&machine);
    require(roomrule_plain_agrees(&machine, machine.brake.closed, &answer));
    require(roomrule_lets(&answer, &g_input.start) == roomrule_plain_lets(&machine, machine.brake.closed, &g_input.start));
    check_filled(&machine, &answer.room);
    return 0;
}
