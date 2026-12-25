#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/treepack/tests/treepack_fuzz_run.h"

enum {
    REPLAY_BUF_ROOM = 512
};

static uint8_t g_replay_whole[TREEPACK_KIT_WHOLE_BYTES];
static uint8_t g_replay_step[TREEPACK_KIT_STEP_BYTES];
static char g_replay_storage[REPLAY_BUF_ROOM];

static void t_valid_whole_records_pass(ctest_t *test) {
    core_buf_t buffer;
    treerows_view empty_view = {.overlay = NULL};
    treepack_kit_fill_whole(g_replay_whole);
    treepack_fuzz_run(g_replay_whole, sizeof g_replay_whole);
    CHECK(test, core_buf_init(&buffer, g_replay_storage, sizeof g_replay_storage));
    CHECK_EQ_U64(test, treepack_write_whole(&buffer, &empty_view), TREEPACK_FINE);
    treepack_fuzz_run((const uint8_t *)core_buf_cstr(&buffer), core_buf_len(&buffer));
}

static void t_difference_and_empty_inputs_pass(ctest_t *test) {
    treepack_head head;
    treepack_kit_fill_step(g_replay_step);
    CHECK_EQ_U64(test, treepack_head_read((core_str_t){(const char *)g_replay_step, sizeof g_replay_step}, &head),
                 TREEPACK_FINE);
    CHECK_EQ_U64(test, head.form, TREEPACK_DIFFERENCE);
    treepack_fuzz_run(g_replay_step, sizeof g_replay_step);
    treepack_fuzz_run(NULL, 0);
}

CTEST_SUITE("treepack_fuzz_replay",
            {"valid_whole_records_pass", t_valid_whole_records_pass},
            {"difference_and_empty_inputs_pass", t_difference_and_empty_inputs_pass})
