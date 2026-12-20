#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/qmpsim/qmpsim.h"

static void t_qmpsim_direct_round_trip_and_close(ctest_t *test) {
    char rec_buf[64];
    char line_buf[64];
    qmpsim_step steps[] = {{QMPSIM_STEP_LINE, core_str_from_cstr("{\"return\":{}}\n")}};
    qmpsim_config cfg = {steps, 1u, rec_buf, sizeof rec_buf, 0u, QMP_IO_OK};
    qmpsim sim;
    size_t sent = 0u;
    size_t got = 0u;
    CHECK(test, qmpsim_init(&sim, &cfg));
    CHECK_EQ_I64(test, qmpsim_connect(&sim, core_str_from_cstr("direct.qmp")), QMP_IO_OK);
    CHECK(test, qmpsim_is_open(&sim));
    CHECK_EQ_I64(test, qmpsim_send(&sim, "hi\n", 3u, &sent), QMP_IO_OK);
    CHECK_EQ_U64(test, sent, 3u);
    CHECK_EQ_I64(test, qmpsim_recv_line(&sim, line_buf, sizeof line_buf, &got), QMP_IO_OK);
    CHECK_EQ_MEM(test, line_buf, got, "{\"return\":{}}", 13u);
    CHECK_EQ_I64(test, qmpsim_close(&sim), QMP_IO_OK);
    CHECK(test, !qmpsim_is_open(&sim));
}

CTEST_SUITE("qmpsim_direct",
            {"qmpsim_direct_round_trip_and_close", t_qmpsim_direct_round_trip_and_close})
