#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/proc/tests/kit.h"

static void t_a_marker_is_in_a_blob_and_in_no_event(ctest_t *test) {
    static const char marker[] = "MARKER-1f2e3d";
    proc_output_stored out;
    proc_exited ended;
    CHECK(test, procd_kit_ready());
    CHECK(test, procd_kit_started(100u, KIT_MARKER, KIT_WALL_MS));
    CHECK(test, procd_kit_copy(KIT_IN_OUTPUT, 100u, &out, sizeof out));
    CHECK_EQ_U64(test, out.stream, PROC_STREAM_STDOUT);
    CHECK_EQ_U64(test, out.index, 0u);
    CHECK_EQ_U64(test, out.length, 14u);
    CHECK(test, procd_kit_blob_holds(out.hash, out.length, marker, sizeof marker - 1u));
    CHECK(test, !procd_kit_log_holds(marker, sizeof marker - 1u));
    CHECK_EQ_U64(test, procd_kit_count(KIT_IN_OUTPUT), 2u);
    CHECK(test, procd_kit_copy(KIT_IN_EXITED, 100u, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.stdout_chunks, 1u);
    CHECK_EQ_U64(test, ended.stderr_chunks, 1u);
}

static void t_a_full_buffer_is_stored_and_the_rest_at_exit(ctest_t *test) {
    proc_output_stored first;
    proc_output_stored second;
    proc_exited ended;
    CHECK(test, procd_kit_ready());
    CHECK(test, procd_kit_started(101u, KIT_FLOOD, KIT_WALL_MS));
    CHECK(test, procd_kit_output_nth(101u, 0u, &first));
    CHECK(test, procd_kit_output_nth(101u, 1u, &second));
    CHECK_EQ_U64(test, first.index, 0u);
    CHECK_EQ_U64(test, first.length, 262144u);
    CHECK_EQ_U64(test, second.index, 1u);
    CHECK_EQ_U64(test, second.length, 131072u);
    CHECK_EQ_U64(test, procd_kit_count(KIT_IN_OUTPUT), 2u);
    CHECK(test, procd_kit_copy(KIT_IN_EXITED, 101u, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.stdout_chunks, 2u);
    CHECK_EQ_U64(test, ended.output_truncated, 0u);
    CHECK_EQ_U64(test, procd_get_counts(&procd_kit.driver).output_bytes, 393216u);
}

static void t_waiting_output_is_stored_after_two_seconds(ctest_t *test) {
    proc_output_stored out;
    CHECK(test, procd_kit_ready());
    CHECK(test, procd_kit_started(102u, KIT_CHATTY, KIT_WALL_MS));
    CHECK(test, procd_kit_find(KIT_IN_OUTPUT, 102u) == NULL);
    procd_kit_advance(1999u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK(test, procd_kit_find(KIT_IN_OUTPUT, 102u) == NULL);
    procd_kit_advance(1u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK(test, procd_kit_copy(KIT_IN_OUTPUT, 102u, &out, sizeof out));
    CHECK_EQ_U64(test, out.length, 5u);
    CHECK_EQ_U64(test, out.stream, PROC_STREAM_STDOUT);
    CHECK_EQ_U64(test, procd_active(&procd_kit.driver), 1u);
}

static void t_more_runs_than_blob_streams_store_at_once(ctest_t *test) {
    uint32_t named = 0;
    procd_kit_reset();
    procd_kit.run_limit = 12u;
    CHECK(test, procd_kit_start());
    for (uint64_t run_id = 110u; run_id < 120u; run_id++) {
        CHECK(test, procd_kit_started(run_id, KIT_CHATTY, KIT_WALL_MS));
    }
    CHECK_EQ_U64(test, procd_active(&procd_kit.driver), 10u);
    procd_kit_advance(2000u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK_EQ_U64(test, procd_kit_count(KIT_IN_OUTPUT), 10u);
    CHECK_EQ_U64(test, procd_kit_count(KIT_IN_BLOB_STORED), 10u);
    CHECK(test, procd_kit_outputs_readable(&named));
    CHECK_EQ_U64(test, named, 10u);
}

static void t_a_refused_store_blocks_the_child_until_space_returns(ctest_t *test) {
    proc_exited ended;
    CHECK(test, procd_kit_ready());
    CHECK_EQ_U64(test, simfs_fault(&procd_kit.blob_fs, &(simfs_fault_t){SIMFS_FAULT_NO_SPACE, 0u}), 1u);
    CHECK(test, procd_kit_started(103u, KIT_FLOOD, KIT_WALL_MS));
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    const procd_run *run = procd_run_of(&procd_kit.driver, 103u);
    const simproc_child *child = simproc_child_of(&procd_kit.world, SIMPROC_FIRST_PID);
    CHECK(test, run != NULL && child != NULL);
    if (run == NULL || child == NULL) return;
    CHECK_EQ_U64(test, run->out_bytes[PPROC_STDOUT], 262144u);
    CHECK_EQ_U64(test, child->state, SIMPROC_RUNNING);
    CHECK_EQ_U64(test, procd_kit_count(KIT_IN_OUTPUT), 0u);
    CHECK_EQ_U64(test, procd_kit_count(KIT_IN_EXITED), 0u);
    CHECK_EQ_U64(test, simfs_fault(&procd_kit.blob_fs, &(simfs_fault_t){SIMFS_FAULT_NONE, 0u}), 1u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK_EQ_U64(test, procd_kit_count(KIT_IN_OUTPUT), 2u);
    CHECK(test, procd_kit_copy(KIT_IN_EXITED, 103u, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.stdout_chunks, 2u);
    CHECK_EQ_U64(test, ended.output_truncated, 0u);
}

CTEST_SUITE("procd_output",
            {"a_marker_is_in_a_blob_and_in_no_event", t_a_marker_is_in_a_blob_and_in_no_event},
            {"a_full_buffer_is_stored_and_the_rest_at_exit", t_a_full_buffer_is_stored_and_the_rest_at_exit},
            {"waiting_output_is_stored_after_two_seconds", t_waiting_output_is_stored_after_two_seconds},
            {"more_runs_than_blob_streams_store_at_once", t_more_runs_than_blob_streams_store_at_once},
            {"a_refused_store_blocks_the_child_until_space_returns",
             t_a_refused_store_blocks_the_child_until_space_returns})
