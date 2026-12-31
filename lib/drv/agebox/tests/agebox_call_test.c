#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/agebox/tests/agebox_kit.h"

static unsigned char room_bytes[AGEBOX_LOCKED_BYTES];
static char large_input[AGEBOX_LOCKED_BYTES + 1];
static char long_opener[AGEBOX_OPENER_BYTES + 2];
static core_str_t many_rows[AGEBOX_OPENERS + 1];
static agebox_kit_state *paused_kit;
static agebox_rc nested_rc;
static unsigned char nested_bytes[64];

static void t_locked_bytes_come_back(ctest_t *test) {
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_openers openers = agebox_kit_three();
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    const simproc_child *child;
    agebox_kit_add_defaults();
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_OK);
    CHECK_EQ_MEM(test, room.bytes, room.len, agebox_kit_locked, agebox_kit_locked_len);
    child = &kit->world.children[0];
    CHECK_EQ_U64(test, child->input_len, agebox_kit_plain_len);
    CHECK_EQ_MEM(test, child->input_text, agebox_kit_plain_len, agebox_kit_plain, agebox_kit_plain_len);
    CHECK_EQ_U64(test, kit->last_args, 7);
    CHECK_EQ_U64(test, kit->last_envs, 0);
    CHECK_EQ_STR(test, kit->box.words[0], "/sim/age");
    CHECK_EQ_STR(test, kit->box.words[1], "-r");
    CHECK_EQ_STR(test, kit->box.words[2], agebox_kit_opener_one);
    CHECK_EQ_STR(test, kit->box.words[3], "-r");
    CHECK_EQ_STR(test, kit->box.words[4], agebox_kit_opener_two);
    CHECK_EQ_STR(test, kit->box.words[5], "-r");
    CHECK_EQ_STR(test, kit->box.words[6], agebox_kit_opener_three);
    CHECK(test, kit->box.words[7] == NULL);
}

static void t_the_own_opener_opens(ctest_t *test) {
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    agebox_kit_add_defaults();
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_open(&kit->box, core_str_from_cstr(agebox_kit_locked), &room), AGEBOX_OK);
    CHECK_EQ_MEM(test, room.bytes, room.len, agebox_kit_plain, agebox_kit_plain_len);
    CHECK_EQ_U64(test, kit->last_args, 4);
    CHECK_EQ_STR(test, kit->box.words[0], "/sim/age");
    CHECK_EQ_STR(test, kit->box.words[1], "-d");
    CHECK_EQ_STR(test, kit->box.words[2], "-i");
    CHECK_EQ_STR(test, kit->box.words[3], "/keys/own");
}

static void t_no_clear_byte_on_disk(ctest_t *test) {
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_openers openers = agebox_kit_three();
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    agebox_kit_add_defaults();
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_open(&kit->box, core_str_from_cstr(agebox_kit_locked), &room), AGEBOX_OK);
    CHECK_EQ_U64(test, kit->open_count, 3);
    CHECK_EQ_U64(test, kit->program_opens, 1);
    CHECK_EQ_U64(test, kit->folder_opens, 2);
    CHECK(test, agebox_kit_open_flags_clean());
    CHECK(test, !kit->saw_plain);
}

static void check_bad_opener(ctest_t *test, agebox_kit_state *kit, const char *text) {
    core_str_t row = core_str_from_cstr(text);
    agebox_openers openers = {&row, 1};
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_BAD_OPENER);
}

static void check_opener_limits(ctest_t *test, agebox_kit_state *kit) {
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    agebox_openers openers = {many_rows, 0};
    memcpy(long_opener, "age1pq1", 7);
    memset(long_opener + 7, 'q', AGEBOX_OPENER_BYTES - 6u);
    long_opener[AGEBOX_OPENER_BYTES + 1u] = '\0';
    check_bad_opener(test, kit, long_opener);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_BAD_OPENER);
    for (size_t index = 0; index < AGEBOX_OPENERS + 1u; index++) {
        many_rows[index] = core_str_from_cstr(agebox_kit_opener_one);
    }
    openers.count = AGEBOX_OPENERS + 1u;
    CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_BAD_OPENER);
    CHECK_EQ_U64(test, simproc_starts(&kit->world, "/sim/age"), 0);
}

static void t_only_the_newer_kind_is_taken(ctest_t *test) {
    static const char *const bad_list[] = {"age1qqqq", "age1pq1", "AGE1PQ1QQQQ", "age1pq1bqqq", "age1pq1qq q", "-o"};
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    agebox_openers openers = {many_rows, AGEBOX_OPENERS};
    agebox_kit_add_defaults();
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    for (size_t index = 0; index < sizeof bad_list / sizeof bad_list[0]; index++) {
        check_bad_opener(test, kit, bad_list[index]);
    }
    check_opener_limits(test, kit);
    long_opener[AGEBOX_OPENER_BYTES] = '\0';
    many_rows[0] = core_str_from_cstr(long_opener);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_OK);
    CHECK_EQ_U64(test, kit->last_args, 65);
}

static void t_sizes_at_their_edges(ctest_t *test) {
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_openers openers = agebox_kit_three();
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    agebox_kit_add_defaults();
    memset(large_input, 'x', sizeof large_input);
    memcpy(large_input, "age-encryption.org/v1\n", 22);
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, (core_str_t){NULL, 0}, &openers, &room), AGEBOX_OK);
    CHECK_EQ_U64(test, kit->world.children[0].input_len, 0);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, (core_str_t){large_input, AGEBOX_CLEAR_BYTES}, &openers, &room), AGEBOX_OK);
    CHECK_EQ_U64(test, kit->world.children[0].input_len, AGEBOX_CLEAR_BYTES);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, (core_str_t){large_input, AGEBOX_CLEAR_BYTES + 1u}, &openers, &room), AGEBOX_TOO_MUCH);
    CHECK_EQ_I64(test, agebox_open(&kit->box, (core_str_t){large_input, AGEBOX_LOCKED_BYTES}, &room), AGEBOX_OK);
    CHECK_EQ_U64(test, kit->world.children[0].input_len, AGEBOX_LOCKED_BYTES);
    CHECK_EQ_I64(test, agebox_open(&kit->box, (core_str_t){large_input, AGEBOX_LOCKED_BYTES + 1u}, &room), AGEBOX_TOO_MUCH);
}

static void t_only_a_locked_file_is_opened(ctest_t *test) {
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    agebox_kit_add_defaults();
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_open(&kit->box, core_str_from_cstr("age-encryption.org/v2\nX"), &room), AGEBOX_OTHER_FORM);
    CHECK_EQ_I64(test, agebox_open(&kit->box, (core_str_t){"age-encryption.org/v1", 21}, &room), AGEBOX_OTHER_FORM);
    CHECK_EQ_I64(test, agebox_open(&kit->box, (core_str_t){NULL, 0}, &room), AGEBOX_OTHER_FORM);
    CHECK_EQ_U64(test, simproc_starts(&kit->world, "/sim/age"), 0);
}

static void check_older_bytes_stay(ctest_t *test, agebox_room *room) {
    CHECK_EQ_U64(test, room->len, 0);
    CHECK_EQ_MEM(test, room->bytes, agebox_kit_plain_len, agebox_kit_plain, agebox_kit_plain_len);
    room->len = agebox_kit_plain_len;
}

static void t_a_call_refused_before_the_start_writes_nothing(ctest_t *test) {
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_openers nobody = {many_rows, 0};
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    agebox_kit_add_defaults();
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_open(&kit->box, core_str_from_cstr(agebox_kit_locked), &room), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_open(&kit->box, core_str_from_cstr("age-encryption.org/v2\nX"), &room), AGEBOX_OTHER_FORM);
    check_older_bytes_stay(test, &room);
    CHECK_EQ_I64(test, agebox_open(&kit->box, (core_str_t){large_input, AGEBOX_LOCKED_BYTES + 1u}, &room), AGEBOX_TOO_MUCH);
    check_older_bytes_stay(test, &room);
    CHECK_EQ_I64(test, agebox_open(&kit->box, (core_str_t){NULL, 1}, &room), AGEBOX_WRONG_CALL);
    check_older_bytes_stay(test, &room);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_locked), &nobody, &room), AGEBOX_BAD_OPENER);
    check_older_bytes_stay(test, &room);
}

static void t_clear_bytes_handed_back_are_no_lock(ctest_t *test) {
    simproc_chunk bad_chunk = {0, agebox_kit_plain, AGEBOX_KIT_PLAIN_LEN, PPROC_STDOUT};
    simproc_program bad_prog = {
        .path = "/sim/age",
        .word = "-r",
        .chunks = &bad_chunk,
        .chunk_count = 1,
        .end = SIMPROC_EXITS,
        .code = 0,
        .reads_input = true,
    };
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_openers openers = agebox_kit_three();
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    memset(room_bytes, 0, sizeof room_bytes);
    agebox_kit_add_program(&bad_prog);
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_OTHER_FORM);
    CHECK_EQ_U64(test, room.len, 0);
    CHECK(test, agebox_kit_zero(room_bytes, sizeof room_bytes));
}

static void t_the_room_at_its_edge(ctest_t *test) {
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_openers openers = agebox_kit_three();
    agebox_room room = {room_bytes, agebox_kit_locked_len, 0};
    agebox_kit_add_defaults();
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_OK);
    room.cap = agebox_kit_locked_len - 1u;
    CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_TOO_MUCH);
}

static void try_nested_open(void) {
    agebox_room inner = {nested_bytes, sizeof nested_bytes, 0};
    if (nested_rc == AGEBOX_OK) {
        nested_rc = agebox_open(&paused_kit->box, core_str_from_cstr(agebox_kit_locked), &inner);
    }
}

static const agebox_kit_pause_ops nested_open_ops = {try_nested_open};

static void t_one_at_a_time(ctest_t *test) {
    simproc_chunk chunk = {0, agebox_kit_locked, AGEBOX_KIT_LOCKED_LEN, PPROC_STDOUT};
    simproc_program slow = {
        .path = "/sim/age",
        .word = "-r",
        .chunks = &chunk,
        .chunk_count = 1,
        .end = SIMPROC_EXITS,
        .end_ms = 10,
        .reads_input = true,
    };
    agebox_openers openers = agebox_kit_three();
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    paused_kit = agebox_kit_begin(0);
    nested_rc = AGEBOX_OK;
    paused_kit->on_pause = &nested_open_ops;
    agebox_kit_add_program(&slow);
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_I64(test, agebox_lock(&paused_kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_OK);
    CHECK_EQ_I64(test, nested_rc, AGEBOX_BUSY);
}

CTEST_SUITE("agebox_call",
            {"locked_bytes_come_back", t_locked_bytes_come_back},
            {"the_own_opener_opens", t_the_own_opener_opens},
            {"no_clear_byte_on_disk", t_no_clear_byte_on_disk},
            {"only_the_newer_kind_is_taken", t_only_the_newer_kind_is_taken},
            {"sizes_at_their_edges", t_sizes_at_their_edges},
            {"only_a_locked_file_is_opened", t_only_a_locked_file_is_opened},
            {"a_call_refused_before_the_start_writes_nothing", t_a_call_refused_before_the_start_writes_nothing},
            {"clear_bytes_handed_back_are_no_lock", t_clear_bytes_handed_back_are_no_lock},
            {"the_room_at_its_edge", t_the_room_at_its_edge},
            {"one_at_a_time", t_one_at_a_time})
