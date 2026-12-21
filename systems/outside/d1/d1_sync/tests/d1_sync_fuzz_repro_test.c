#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/outside/d1/d1_sync/tests/d1_sync_fuzz.h"

static void t_d1_sync_fuzz_repro_event_content_stream(ctest_t *test) {
    CHECK_EQ_U64(test, d1_sync_fuzz_known(D1_OP_EVENT_CONTENT) ? 1u : 0u, 1);
    CHECK_EQ_U64(test, fuzz_stream_of(D1_OP_EVENT_CONTENT), D1_SYNC_STREAM_EVENT_CONTENT);
}

CTEST_SUITE("d1_sync_fuzz_repro", {"fuzz_input_event_content_is_known_on_its_stream",
                                   t_d1_sync_fuzz_repro_event_content_stream})
