#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/io/posix_proc/posix_proc.h"
#include "lib/sim/hostsim/tests/fixture.h"
#include "lib/sim/simproc/simproc.h"

static simproc procs;
static pproc_t proc;

static const simproc_program HANG = {.path = "/bin/hang-sim", .end = SIMPROC_HANGS};

static void procs_ended(void *context) {
    simproc_parent_died(context);
}

static const hostsim_process_ops procs_ended_ops = {.ended = procs_ended};

static bool serving_with_procs(void) {
    hostsim_config config = {.root = &fix_root, .process_ended = &procs_ended_ops, .process_context = &procs};
    if (!fix_init_with(&config)) {
        return false;
    }
    if (!simproc_init(&procs, simclock_port(&fix_sim.clock), 0u) || !simproc_program_add(&procs, &HANG)) {
        return false;
    }
    return fix_start() == HOSTSIM_RUNNING;
}

static pproc_rc_t start_hang(void) {
    static char *const words[] = {"hang", NULL};
    static char *const environment[] = {NULL};
    pproc_start_t spec = {"/bin/hang-sim", words, environment, 3, {0u, 0u, 0u}};
    if (!pproc_init(&proc, simproc_table(), &procs) || pproc_start(&proc, &spec) != PPROC_OK) {
        return PPROC_ERR;
    }
    return pproc_start_poll(&proc);
}

static void t_a_crash_ends_the_children_of_the_dead_process(ctest_t *test) {
    CHECK(test, serving_with_procs());
    CHECK_EQ_I64(test, start_hang(), PPROC_OK);
    CHECK_EQ_I64(test, hostsim_run_for(&fix_sim, 1000), HOSTSIM_RUNNING);
    hostsim_crash(&fix_sim);
    CHECK_EQ_U64(test, procs.death_kills, 1u);
    CHECK_EQ_U64(test, procs.parent_deaths, 1u);
    CHECK_EQ_U64(test, simproc_open_fds(&procs), 0u);
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, start_hang(), PPROC_OK);
    CHECK_EQ_I64(test, pproc_pid(&proc), SIMPROC_FIRST_PID + 1);
    CHECK_EQ_U64(test, simproc_starts(&procs, "/bin/hang-sim"), 2u);
}

static void t_a_clean_stop_also_ends_the_children(ctest_t *test) {
    CHECK(test, serving_with_procs());
    CHECK_EQ_I64(test, start_hang(), PPROC_OK);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, procs.death_kills, 1u);
    CHECK_EQ_U64(test, simproc_open_fds(&procs), 0u);
    CHECK(test, fix_replays_same());
}

static void t_a_host_without_a_process_world_is_unchanged(ctest_t *test) {
    CHECK(test, fix_init());
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    hostsim_crash(&fix_sim);
    CHECK_EQ_I64(test, fix_start(), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, hostsim_stop(&fix_sim), ROOT_EXIT_OK);
}

CTEST_SUITE("hostsim_procs",
    {"a_crash_ends_the_children_of_the_dead_process", t_a_crash_ends_the_children_of_the_dead_process},
    {"a_clean_stop_also_ends_the_children", t_a_clean_stop_also_ends_the_children},
    {"a_host_without_a_process_world_is_unchanged", t_a_host_without_a_process_world_is_unchanged})
