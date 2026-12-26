#include <errno.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/readsim/readsim.h"

static readsim sim;

static void readsim_test_bytes_both_ways(ctest_t *test) {
    char got[16] = {0};
    uint32_t number = 0u;
    readsim_reset(&sim);
    qmp_sys sys = readsim_sys();
    CHECK_EQ_I64(test, sys.connect(&sim, sys.socket(&sim), "reader"), 0);
    CHECK_EQ_I64(test, sys.send(&sim, READSIM_DESCRIPTOR, "read 41\nread 42 links\n", 22u), 22);
    CHECK_EQ_U64(test, readsim_asked(&sim, &number), 2u);
    CHECK_EQ_U64(test, number, 42u);
    CHECK_EQ_STR(test, readsim_last_question(&sim), "read 42 links\n");
    CHECK(test, readsim_say_text(&sim, "abcdef"));
    sim.recv_chunk = 4u;
    CHECK_EQ_I64(test, sys.recv(&sim, READSIM_DESCRIPTOR, got, sizeof got), 4);
    CHECK_EQ_I64(test, sys.recv(&sim, READSIM_DESCRIPTOR, got, sizeof got), 2);
    CHECK_EQ_I64(test, sys.recv(&sim, READSIM_DESCRIPTOR, got, sizeof got), -EAGAIN);
}

static void readsim_test_gone(ctest_t *test) {
    char got[4];
    readsim_reset(&sim);
    qmp_sys sys = readsim_sys();
    sim.refuses = true;
    CHECK_EQ_I64(test, sys.connect(&sim, READSIM_DESCRIPTOR, "reader"), -ECONNREFUSED);
    sim.refuses = false;
    CHECK_EQ_I64(test, sys.connect(&sim, READSIM_DESCRIPTOR, "reader"), 0);
    readsim_hang_up(&sim);
    CHECK_EQ_I64(test, sys.recv(&sim, READSIM_DESCRIPTOR, got, sizeof got), 0);
    CHECK_EQ_I64(test, sys.send(&sim, READSIM_DESCRIPTOR, "x", 1u), -EPIPE);
    CHECK_EQ_I64(test, sys.close(&sim, READSIM_DESCRIPTOR), 0);
    CHECK_EQ_U64(test, sim.closes, 1u);
}

CTEST_SUITE("readsim",
            {"readsim_test_bytes_both_ways", readsim_test_bytes_both_ways},
            {"readsim_test_gone", readsim_test_gone})
