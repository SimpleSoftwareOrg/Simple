#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/agebox/tests/agebox_kit.h"

enum {
    EARLY_INPUT = 100000,
    SPLIT_OUTPUT = 200000,
    CHUNK_COUNT = 16,
    CHUNK_BYTES = 65536
};

static unsigned char room_bytes[AGEBOX_CLEAR_BYTES];
static unsigned char big_bytes[AGEBOX_CLEAR_BYTES];
static char early_bytes[EARLY_INPUT];
static simproc_chunk big_chunks[CHUNK_COUNT];

static void fill_big_chunks(void) {
    for (size_t index = 0; index < sizeof big_bytes; index++) {
        big_bytes[index] = (unsigned char)('a' + (index % 26u));
    }
    memcpy(big_bytes, "age-encryption.org/v1\n", 22);
    for (uint32_t index = 0; index < CHUNK_COUNT; index++) {
        big_chunks[index] = (simproc_chunk){0, big_bytes + (size_t)index * CHUNK_BYTES, CHUNK_BYTES, PPROC_STDOUT};
    }
}

static void t_a_refusal_is_only_a_code(ctest_t *test) {
    simproc_chunk chunks[2] = {
        {0, agebox_kit_plain, AGEBOX_KIT_PLAIN_LEN, PPROC_STDOUT},
        {0, "secret words", 12, PPROC_STDERR},
    };
    simproc_program prog = {
        .path = "/sim/age",
        .word = "-d",
        .chunks = chunks,
        .chunk_count = 2,
        .end = SIMPROC_EXITS,
        .code = 1,
        .reads_input = true,
    };
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    memset(room_bytes, 0, sizeof room_bytes);
    agebox_kit_add_program(&prog);
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_open(&kit->box, core_str_from_cstr(agebox_kit_locked), &room), AGEBOX_REFUSED);
    CHECK_EQ_U64(test, room.len, 0);
    CHECK(test, agebox_kit_zero(room_bytes, sizeof room_bytes));
    CHECK(test, agebox_kit_zero(kit->box.work, sizeof kit->box.work));
}

static void t_a_signal_is_no_refusal(ctest_t *test) {
    simproc_chunk chunk = {0, agebox_kit_plain, AGEBOX_KIT_PLAIN_LEN, PPROC_STDOUT};
    simproc_program prog = {
        .path = "/sim/age",
        .word = "-d",
        .chunks = &chunk,
        .chunk_count = 1,
        .end = SIMPROC_DIES,
        .code = 9,
        .reads_input = true,
    };
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    memset(room_bytes, 0, sizeof room_bytes);
    agebox_kit_add_program(&prog);
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_open(&kit->box, core_str_from_cstr(agebox_kit_locked), &room), AGEBOX_BROKEN);
    CHECK_EQ_U64(test, room.len, 0);
    CHECK(test, agebox_kit_zero(room_bytes, sizeof room_bytes));
}

static void t_a_start_that_fails(ctest_t *test) {
    simproc_program broken = {.path = "/sim/age", .exec_error = ENOENT};
    simproc_fault no_fork = {SIMPROC_CALL_FORK, 0, EAGAIN};
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_openers openers = agebox_kit_three();
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    agebox_kit_add_program(&broken);
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_NOT_STARTED);
    kit = agebox_kit_begin(0);
    agebox_kit_add_defaults();
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    simproc_fault_arm(&kit->world, &no_fork);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_NOT_STARTED);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_OK);
}

static void run_early(ctest_t *test, int32_t exit_code, agebox_rc wanted) {
    simproc_program prog = {.path = "/sim/age", .word = "-r", .end = SIMPROC_EXITS, .code = exit_code};
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_openers openers = agebox_kit_three();
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    memset(early_bytes, 'e', sizeof early_bytes);
    agebox_kit_add_program(&prog);
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, (core_str_t){early_bytes, sizeof early_bytes}, &openers, &room), wanted);
}

static void t_a_program_that_leaves_early(ctest_t *test) {
    run_early(test, 1, AGEBOX_REFUSED);
    run_early(test, 0, AGEBOX_BROKEN);
}

static void t_large_both_ways_does_not_stand_still(ctest_t *test) {
    simproc_program prog = {
        .path = "/sim/age",
        .word = "-r",
        .chunks = big_chunks,
        .chunk_count = CHUNK_COUNT,
        .end = SIMPROC_EXITS,
        .reads_input = true,
    };
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_openers openers = agebox_kit_three();
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    fill_big_chunks();
    kit->holds_input = true;
    agebox_kit_add_program(&prog);
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, (core_str_t){(const char *)big_bytes, sizeof big_bytes}, &openers, &room), AGEBOX_OK);
    CHECK_EQ_U64(test, room.len, sizeof big_bytes);
    CHECK(test, agebox_kit_now() < 2000u);
}

static void run_deadline_case(ctest_t *test, const simproc_program *prog, agebox_rc wanted) {
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_openers openers = agebox_kit_three();
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    agebox_kit_add_program(prog);
    agebox_kit_add_defaults();
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_open(&kit->box, core_str_from_cstr(agebox_kit_locked), &room), wanted);
    CHECK_EQ_U64(test, agebox_kit_now(), AGEBOX_KIT_START_MS + AGEBOX_WAIT_MS);
    CHECK_EQ_U64(test, simproc_open_fds(&kit->world), 0);
    CHECK(test, kit->world.children[0].state == SIMPROC_REAPED);
    if (wanted != AGEBOX_OK) {
        CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_OK);
    }
}

static void t_ten_seconds_and_no_more(ctest_t *test) {
    simproc_program exact = {.path = "/sim/age", .word = "-d", .end = SIMPROC_EXITS, .end_ms = 10000, .reads_input = true};
    simproc_program late = {.path = "/sim/age", .word = "-d", .end = SIMPROC_EXITS, .end_ms = 10001, .reads_input = true};
    simproc_program hang = {.path = "/sim/age", .word = "-d", .end = SIMPROC_HANGS, .reads_input = true};
    simproc_program deaf = {.path = "/sim/age", .word = "-d", .end = SIMPROC_HANGS, .ignores_term = true, .reads_input = true};
    run_deadline_case(test, &exact, AGEBOX_OK);
    run_deadline_case(test, &late, AGEBOX_TOO_LATE);
    run_deadline_case(test, &hang, AGEBOX_TOO_LATE);
    run_deadline_case(test, &deaf, AGEBOX_TOO_LATE);
}

static void t_split_reads_change_nothing(ctest_t *test) {
    simproc_chunk chunks[4];
    simproc_program prog = {.path = "/sim/age", .word = "-r", .chunks = chunks, .chunk_count = 4, .end = SIMPROC_EXITS, .reads_input = true};
    fill_big_chunks();
    chunks[0] = (simproc_chunk){0, big_bytes, 65536, PPROC_STDOUT};
    chunks[1] = (simproc_chunk){0, big_bytes + 65536, 65536, PPROC_STDOUT};
    chunks[2] = (simproc_chunk){0, big_bytes + 131072, 65536, PPROC_STDOUT};
    chunks[3] = (simproc_chunk){0, big_bytes + 196608, SPLIT_OUTPUT - 196608, PPROC_STDOUT};
    for (uint64_t seed = 1; seed <= 50u; seed++) {
        agebox_kit_state *kit = agebox_kit_begin(seed);
        agebox_openers openers = agebox_kit_three();
        agebox_room room = {room_bytes, sizeof room_bytes, 0};
        agebox_kit_add_program(&prog);
        CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
        CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_OK);
        CHECK_EQ_MEM(test, room.bytes, room.len, big_bytes, SPLIT_OUTPUT);
    }
}

CTEST_SUITE("agebox_run",
            {"a_refusal_is_only_a_code", t_a_refusal_is_only_a_code},
            {"a_signal_is_no_refusal", t_a_signal_is_no_refusal},
            {"a_start_that_fails", t_a_start_that_fails},
            {"a_program_that_leaves_early", t_a_program_that_leaves_early},
            {"large_both_ways_does_not_stand_still", t_large_both_ways_does_not_stand_still},
            {"ten_seconds_and_no_more", t_ten_seconds_and_no_more},
            {"split_reads_change_nothing", t_split_reads_change_nothing})
