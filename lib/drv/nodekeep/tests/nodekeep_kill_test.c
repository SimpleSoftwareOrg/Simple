#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/nodekeep/tests/nodekeep_kit.h"

enum { SEQ = 41, TURN_MS = 100, TURNS = 60, STOP_TURN = 3, STEPS_MOST = 200, SECOND_KILLS = 12, KILLS = 2 };

typedef struct story {
    uint32_t start_ms;
    bool endless;
    bool stopped;
    bool holds_stops;
    uint32_t memory;
    uint8_t cause;
} story;

typedef struct head {
    bool stored;
    bool denied;
    uint8_t cause;
    uint32_t kills;
    uint64_t next_kill;
    bool machine_dies;
} head;

static kit bench;
static head master;

static bool is_dead(void) {
    return bench.place.node_killed || !machinesim_is_up(&bench.place.machine);
}

static void arm(uint64_t step) {
    if (step != 0u) (void)machinesim_crash_at(&bench.place.machine, step);
}

static bool recover(void) {
    while (is_dead()) {
        const bool good = master.machine_dies ? world_reboot(&bench.place) : world_revive(&bench.place);
        if (!good || master.kills == KILLS) return false;
        bench.place.node_killed = false;
        master.kills++;
        arm(master.next_kill);
        master.next_kill = 0;
        if (!nodekeep_kit_restart(&bench) && !is_dead()) return false;
    }
    return true;
}

static uint8_t next_verb(const story *tale, uint32_t turn) {
    if (master.stored) return NODEWORK_FORGET;
    return tale->stopped && turn >= STOP_TURN ? NODEWORK_STOP : NODEWORK_RUN;
}

static bool read_report(void) {
    const nodework_seen seen = kit_seen(&bench, SEQ);
    if (seen.phase == NODEWORK_ENDED && !master.stored) {
        master.stored = true;
        master.cause = seen.cause;
    }
    if (bench.refusals > 0u && !master.stored) master.denied = true;
    return seen.phase != NODEWORK_ENDED || seen.cause == master.cause;
}

static bool head_turn(const story *tale, uint32_t turn) {
    const bool shown = kit_seen(&bench, SEQ).phase != 0u;
    if (!read_report()) return false;
    if (!master.denied && (!master.stored || shown)) (void)kit_order(&bench, next_verb(tale, turn), SEQ);
    if (!recover()) return false;
    (void)kit_pass(&bench, TURN_MS);
    return recover();
}

static bool begin(const story *tale, uint64_t step) {
    if (!nodekeep_kit_open(&bench) || !world_open(&bench.place)) return false;
    bench.place.start_ms = tale->start_ms;
    bench.place.endless = tale->endless;
    bench.place.keeps_disk = !master.machine_dies;
    bench.want.demand.memory_bytes = tale->memory;
    arm(step);
    return nodekeep_kit_restart(&bench) ? recover() : is_dead() && recover();
}

static bool is_settled(const story *tale) {
    const uint32_t begun = kit_begun(&bench, SEQ);
    if (bench.place.lives[SEQ].over == 1u && master.cause != tale->cause) return false;
    return begun == 0u ? master.stored || master.denied : begun == 1u && master.stored;
}

static bool late_run_is_refused(void) {
    const uint32_t begun = kit_begun(&bench, SEQ);
    const uint32_t refusals = bench.refusals;
    bench.want.demand.memory_bytes = 1;
    return kit_order(&bench, NODEWORK_RUN, SEQ) && kit_pass(&bench, TURN_MS * TURNS) && kit_begun(&bench, SEQ) == begun &&
           bench.refusals == refusals + 1u;
}

static bool is_empty(void) {
    return bench.head.count == 0u && !world_holds(&bench.place, SEQ, ATTEMPTFILE_SPEC) &&
           !world_holds(&bench.place, SEQ, ATTEMPTFILE_STARTED) && !world_holds(&bench.place, SEQ, ATTEMPTFILE_END);
}

static bool tell(const story *tale, uint64_t step, uint64_t second) {
    const head fresh = {.next_kill = second, .machine_dies = master.machine_dies};
    master = fresh;
    if (!begin(tale, step)) return false;
    for (uint32_t turn = 0; turn < TURNS; turn++) {
        bench.place.holds_stops = tale->holds_stops && turn < TURNS / 2;
        if (!bench.place.holds_stops) world_let_stop(&bench.place);
        if (!recover() || !head_turn(tale, turn)) return false;
    }
    (void)simfs_fault(&bench.place.machine.disk, &(simfs_fault_t){SIMFS_FAULT_NONE, 0});
    return is_settled(tale) && late_run_is_refused() && is_empty();
}

static void kill_everywhere(ctest_t *test, const story *tale) {
    for (uint64_t second = 0; second <= SECOND_KILLS; second++) {
        uint64_t step = 0;
        do {
            step++;
            if (!tell(tale, step, second)) CHECK_EQ_U64(test, step * 1000u + second, 0);
        } while (master.kills > 0u && step < STEPS_MOST);
        CHECK(test, step > 12u && step < STEPS_MOST);
    }
}

static void both_kinds(ctest_t *test, const story *tale) {
    master.machine_dies = true;
    kill_everywhere(test, tale);
    master.machine_dies = false;
    kill_everywhere(test, tale);
}

static void t_a_kill_at_any_file_step_of_run_and_forget_keeps_the_end(ctest_t *test) {
    both_kinds(test, &(story){.start_ms = 250, .memory = 1, .cause = NODEWORK_CAUSE_EXIT});
}

static void t_a_kill_at_any_file_step_of_a_stop_keeps_the_end(ctest_t *test) {
    both_kinds(test, &(story){.start_ms = 50, .endless = true, .stopped = true, .memory = 1, .cause = NODEWORK_CAUSE_STOPPED});
}

static void t_a_kill_at_any_file_step_of_a_stop_while_starting_starts_nothing_twice(ctest_t *test) {
    both_kinds(test, &(story){.start_ms = 9000, .stopped = true, .memory = 1});
    both_kinds(test, &(story){.start_ms = 700, .endless = true, .stopped = true, .holds_stops = true, .memory = 1,
                              .cause = NODEWORK_CAUSE_STOPPED});
}

static void t_a_kill_at_any_file_step_of_a_no_starts_nothing(ctest_t *test) {
    const story tale = {.memory = KIT_MEMORY + 1};
    master.machine_dies = true;
    for (uint32_t round = 0; round < 2u; round++) {
        for (uint64_t step = 1; step <= 10u; step++) {
            CHECK(test, tell(&tale, step, 0) && kit_begun(&bench, SEQ) == 0u && master.denied);
        }
        CHECK_EQ_U64(test, master.kills, 0);
        master.machine_dies = false;
    }
}

CTEST_SUITE("nodekeep_kill",
            {"a_kill_at_any_file_step_of_run_and_forget_keeps_the_end", t_a_kill_at_any_file_step_of_run_and_forget_keeps_the_end},
            {"a_kill_at_any_file_step_of_a_stop_keeps_the_end", t_a_kill_at_any_file_step_of_a_stop_keeps_the_end},
            {"a_kill_at_a_file_step_of_a_stop_while_starting_starts_none_twice",
             t_a_kill_at_any_file_step_of_a_stop_while_starting_starts_nothing_twice},
            {"a_kill_at_any_file_step_of_a_no_starts_nothing", t_a_kill_at_any_file_step_of_a_no_starts_nothing})
