#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/fleetsim/tests/fleetsweep.h"
#include "lib/sim/testfit/testfit.h"

enum { STREAM_MACHINES = 0, STREAM_JOBS, STREAM_FAULTS, STREAM_LATE_JOBS };

enum { PERCENT = 100, PERMILLE = 1000, SECOND_MS = 1000, JOBS_LEAST = 12, HOSTS_LEAST = 4, FAULTS_LEAST = 5, FAULTS_MOST = 16,
       ARRIVALS_MS = 240000, FAULTS_FROM_MS = 1000, FAULTS_TO_MS = 300000, SHORT_MS = 10000, STEPS_MOST = 60,
       WALL_USUAL_MS = 600000, WALL_LEAST_MS = 5000, WALL_MOST_MS = 60000, START_USUAL_MS = 60000, STEP_LEAST_MS = 200,
       STEP_MOST_MS = 40000, CODES = 4, SMALL = 60, MEDIUM = 85, EXCLUSIVE = 30, ENDLESS = 5, OVER_MEMORY = 9, OVER_DISK = 12,
       SLOW_START = 8, FOCUSED = 50, ON_THE_HEAD = 25, AT_A_STEP = 50, BRIEF = 40, LATE_ORDERS = 20, LATE_ROWS = 5,
       LATE_LEAST_MS = 60000, LATE_MOST_MS = 180000, AFTER_PART = 4, AFTER_LEAST_MS = 110000, AFTER_GAP_MS = 20000 };

typedef struct span {
    uint32_t least;
    uint32_t most;
} span;

typedef struct fault_span {
    span lasts_ms;
    span amount;
} fault_span;

static const fault_span spans[FLEETSIM_FAULT_KINDS] = {
    [FLEETSIM_LINK_CUT] = {{500, 150000}, {0, 0}},
    [FLEETSIM_LINK_LOSS] = {{500, 150000}, {100000, 1000000}},
    [FLEETSIM_LINK_DOUBLING] = {{500, 150000}, {100000, 1000000}},
    [FLEETSIM_LINK_DELAY] = {{500, 150000}, {100, 60000}},
    [FLEETSIM_LINK_STALL] = {{500, 90000}, {0, 0}},
    [FLEETSIM_PROCESS_KILL] = {{100, 90000}, {0, 0}},
    [FLEETSIM_MACHINE_CRASH] = {{1000, 120000}, {0, 0}},
    [FLEETSIM_MACHINE_STALL] = {{1000, 30000}, {0, 0}},
    [FLEETSIM_WALL_JUMP] = {{0, 0}, {1, 2000000000}},
};

static const fleetsim_fault_kind kinds[FLEETSIM_FAULT_KINDS] = {
    [FLEETSIM_LINK_CUT] = FLEETSIM_LINK_CUT,           [FLEETSIM_LINK_LOSS] = FLEETSIM_LINK_LOSS,
    [FLEETSIM_LINK_DOUBLING] = FLEETSIM_LINK_DOUBLING, [FLEETSIM_LINK_DELAY] = FLEETSIM_LINK_DELAY,
    [FLEETSIM_LINK_STALL] = FLEETSIM_LINK_STALL,       [FLEETSIM_PROCESS_KILL] = FLEETSIM_PROCESS_KILL,
    [FLEETSIM_MACHINE_CRASH] = FLEETSIM_MACHINE_CRASH, [FLEETSIM_MACHINE_STALL] = FLEETSIM_MACHINE_STALL,
    [FLEETSIM_WALL_JUMP] = FLEETSIM_WALL_JUMP};

static uint32_t between(simrng_t *random, span range) {
    return range.least + (simrng_below(random, (uint64_t)range.most - range.least + 1u) & UINT32_MAX);
}

static bool happens(simrng_t *random, uint32_t percent) {
    return simrng_below(random, PERCENT) < percent;
}

static uint64_t part_of(uint64_t figure, uint32_t permille) {
    return figure / PERMILLE * permille + 1u;
}

static uint32_t part_of_32(uint64_t figure, uint32_t permille) {
    return (figure * permille / PERMILLE & UINT32_MAX) + 1u;
}

static span size_of(simrng_t *random) {
    const uint64_t draw = simrng_below(random, PERCENT);
    if (draw < SMALL) return (span){10, 150};
    return draw < MEDIUM ? (span){150, 500} : (span){600, 950};
}

static void make_demand(fleetsweep_job *job, const machinesim_profile *machine, simrng_t *random) {
    const span size = size_of(random);
    job->demand = (nodework_demand){.memory_bytes = part_of(machine->memory_bytes, between(random, size))};
    job->demand.disk_bytes = part_of(machine->disk_bytes, between(random, size));
    job->demand.network_bytes = part_of(machine->network_bytes, between(random, (span){1, size.most}));
    job->demand.cpu_milli = part_of_32(machine->cores_milli, between(random, (span){10, size.most}));
    job->demand.disk_operations = part_of_32(machine->disk_ops, between(random, (span){1, size.most}));
}

static void make_step(boxsim_step *step, const nodework_demand *demand, simrng_t *random) {
    const uint32_t most[BOXSIM_SHARED] = {[BOXSIM_CPU] = demand->cpu_milli, [BOXSIM_DISK_OPS] = demand->disk_operations,
                                          [BOXSIM_NETWORK] = testfit_u32(demand->network_bytes)};
    for (uint32_t shared = 0; shared < BOXSIM_SHARED; shared++) {
        const uint32_t lasts_ms = between(random, (span){STEP_LEAST_MS, happens(random, BRIEF) ? SECOND_MS : STEP_MOST_MS});
        step->most[shared] = most[shared];
        step->work[shared] = (uint64_t)most[shared] * lasts_ms / SECOND_MS;
    }
    step->memory_bytes = part_of(demand->memory_bytes, between(random, (span){100, 990})) - 1u;
    step->disk_bytes = part_of(demand->disk_bytes, between(random, (span){100, 990})) - 1u;
}

static void make_end(fleetsweep_job *job, simrng_t *random) {
    const uint64_t draw = simrng_below(random, PERCENT);
    boxsim_step *last = &job->script.steps[job->script.step_count - 1u];
    if (draw < ENDLESS) {
        job->script.endless = true;
        job->wall_limit_ms = between(random, (span){WALL_LEAST_MS, WALL_MOST_MS});
    } else if (draw < OVER_MEMORY) {
        last->memory_bytes = job->demand.memory_bytes + 1u;
    } else if (draw < OVER_DISK) {
        last->disk_bytes = job->demand.disk_bytes + 1u;
    }
}

static void make_job(fleetsweep_plan *plan, uint32_t index, simrng_t *random) {
    fleetsweep_job *job = &plan->jobs[index];
    const uint32_t node = between(random, (span){1, plan->hosts - 1u});
    make_demand(job, &plan->profiles[node], random);
    job->wall_limit_ms = WALL_USUAL_MS;
    job->work_class = happens(random, EXCLUSIVE) ? NODEWORK_EXCLUSIVE : NODEWORK_PURE;
    job->script.step_count = between(random, (span){1, BOXSIM_STEPS});
    job->script.start_ms = between(random, (span){0, happens(random, BRIEF) ? SECOND_MS : START_USUAL_MS});
    if (happens(random, SLOW_START)) job->script.start_ms = between(random, (span){START_USUAL_MS, BOXSIM_START_MOST_MS});
    job->script.code = between(random, (span){0, CODES - 1u});
    job->script.digest = simrng_u64(random);
    for (uint32_t step = 0; step < job->script.step_count; step++) make_step(&job->script.steps[step], &job->demand, random);
    make_end(job, random);
}

static void make_jobs(fleetsweep_plan *plan, simrng_t *random) {
    uint32_t at_ms = 0;
    plan->job_count = between(random, (span){JOBS_LEAST, FLEETSWEEP_JOBS});
    for (uint32_t index = 0; index < plan->job_count; index++) {
        make_job(plan, index, random);
        if (!happens(random, BRIEF)) at_ms += between(random, (span){0, 2u * ARRIVALS_MS / plan->job_count});
        plan->jobs[index].at_ms = at_ms;
    }
}

static int32_t amount_of(fleetsim_fault_kind kind, simrng_t *random) {
    const int32_t amount = (int32_t)between(random, spans[kind].amount);
    const bool stops = kind == FLEETSIM_PROCESS_KILL || kind == FLEETSIM_MACHINE_CRASH;
    if (stops) return happens(random, AT_A_STEP) ? (int32_t)between(random, (span){1, STEPS_MOST}) : 0;
    return kind == FLEETSIM_WALL_JUMP && happens(random, PERCENT / 2) ? -amount : amount;
}

static uint16_t a_node(const fleetsweep_plan *plan, simrng_t *random) {
    return testfit_u16(between(random, (span){1, plan->hosts - 1u}));
}

static fleetsim_fault make_fault(const fleetsweep_plan *plan, uint16_t focus, simrng_t *random) {
    const fleetsim_fault_kind kind = kinds[between(random, (span){FLEETSIM_LINK_CUT, FLEETSIM_WALL_JUMP})];
    const uint16_t node = focus != 0 ? focus : a_node(plan, random);
    fleetsim_fault fault = {.at_ms = between(random, (span){FAULTS_FROM_MS, FAULTS_TO_MS}), .kind = kind, .host = node};
    span lasts_ms = spans[kind].lasts_ms;
    if (happens(random, BRIEF) && lasts_ms.most > SHORT_MS) lasts_ms.most = SHORT_MS;
    fault.lasts_ms = between(random, lasts_ms);
    fault.amount = amount_of(kind, random);
    if (kind <= FLEETSIM_LINK_STALL && happens(random, PERCENT / 2)) {
        fault.host = FLEETSIM_HEAD;
        fault.other = node;
    }
    if (kind > FLEETSIM_LINK_STALL && happens(random, ON_THE_HEAD)) fault.host = FLEETSIM_HEAD;
    return fault;
}

static void make_late_orders(fleetsweep_plan *plan, simrng_t *random) {
    const uint16_t node = a_node(plan, random);
    const uint32_t at_ms = between(random, (span){FAULTS_FROM_MS, FAULTS_TO_MS / 2});
    const uint32_t late_ms = between(random, (span){LATE_LEAST_MS, LATE_MOST_MS});
    const fleetsim_fault link = {.at_ms = at_ms, .lasts_ms = LATE_MOST_MS, .kind = FLEETSIM_LINK_DOUBLING, .amount = NETSIM_MILLION,
                                 .other = node};
    fleetsim_fault *rows = &plan->faults[plan->fault_count];
    rows[0] = link;
    rows[1] = link;
    rows[1].kind = FLEETSIM_LINK_DELAY;
    rows[1].amount = (int32_t)late_ms;
    for (uint32_t kill = 2; kill < LATE_ROWS; kill++) {
        rows[kill] = (fleetsim_fault){.lasts_ms = SECOND_MS, .kind = FLEETSIM_PROCESS_KILL, .host = node};
        rows[kill].at_ms = at_ms + between(random, (span){0, LATE_MOST_MS + late_ms});
    }
    plan->fault_count += LATE_ROWS;
}

static void make_late_jobs(fleetsweep_plan *plan, simrng_t *random) {
    const uint64_t quiet_ms = fleetsweep_plan_quiet_ms(plan);
    uint32_t at_ms = (quiet_ms & UINT32_MAX) + AFTER_LEAST_MS;
    for (uint32_t index = plan->job_count - plan->job_count / AFTER_PART; index < plan->job_count; index++) {
        at_ms += between(random, (span){0, AFTER_GAP_MS});
        plan->jobs[index].at_ms = at_ms;
    }
}

static void make_faults(fleetsweep_plan *plan, simrng_t *random) {
    const uint16_t focus = happens(random, FOCUSED) ? a_node(plan, random) : 0;
    plan->fault_count = between(random, (span){FAULTS_LEAST, FAULTS_MOST});
    for (uint32_t index = 0; index < plan->fault_count; index++) plan->faults[index] = make_fault(plan, focus, random);
    if (happens(random, LATE_ORDERS)) make_late_orders(plan, random);
}

void fleetsweep_plan_make(fleetsweep_plan *plan, uint64_t seed) {
    simrng_t root;
    simrng_t random;
    memset(plan, 0, sizeof *plan);
    plan->seed = seed;
    simrng_seed(&root, seed);
    simrng_split(&root, STREAM_MACHINES, &random);
    plan->hosts = between(&random, (span){HOSTS_LEAST, FLEETSWEEP_HOSTS});
    for (uint32_t host = 0; host < plan->hosts; host++) {
        plan->profiles[host] = machinesim_vary(&machinesim_profiles[simrng_below(&random, MACHINESIM_PROFILES)], &random);
    }
    simrng_split(&root, STREAM_JOBS, &random);
    make_jobs(plan, &random);
    simrng_split(&root, STREAM_FAULTS, &random);
    make_faults(plan, &random);
    simrng_split(&root, STREAM_LATE_JOBS, &random);
    make_late_jobs(plan, &random);
}

uint64_t fleetsweep_plan_quiet_ms(const fleetsweep_plan *plan) {
    uint64_t quiet_ms = 0;
    for (uint32_t index = 0; index < plan->fault_count; index++) {
        const fleetsim_fault *fault = &plan->faults[index];
        uint64_t end_ms = (uint64_t)fault->at_ms + fault->lasts_ms;
        if (fault->kind == FLEETSIM_LINK_DELAY) end_ms += (uint32_t)fault->amount;
        quiet_ms = end_ms > quiet_ms ? end_ms : quiet_ms;
    }
    return quiet_ms;
}
