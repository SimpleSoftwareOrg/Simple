#include <errno.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/agebox/tests/agebox_kit.h"

static unsigned char room_bytes[AGEBOX_LOCKED_BYTES];
static char long_path[AGEBOX_PATH_BYTES + 1];

static const uint8_t zero_program_digest[AGEBOX_DIGEST_BYTES] = {
    0x83, 0xee, 0x47, 0x24, 0x53, 0x98, 0xad, 0xee, 0x79, 0xbd, 0x9c, 0x0a, 0x8b, 0xc5, 0x7b, 0x82,
    0x1e, 0x92, 0xab, 0xa1, 0x0f, 0x5f, 0x9a, 0xde, 0x8a, 0x5d, 0x1f, 0xae, 0x4d, 0x8c, 0x43, 0x02,
};

static void t_the_right_program_is_taken(ctest_t *test) {
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_kit_add_defaults();
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OK);
    CHECK_EQ_U64(test, kit->program_opens, 1);
    CHECK_EQ_U64(test, kit->program_closes, 1);
    CHECK(test, kit->box.ready);
}

static void t_another_program_file_is_refused(ctest_t *test) {
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_openers openers = agebox_kit_three();
    agebox_room room = {room_bytes, sizeof room_bytes, 0};
    agebox_kit_add_defaults();
    kit->program_bytes = "pretend age 1.4.1\n";
    kit->program_size = strlen(kit->program_bytes);
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OTHER_PROGRAM);
    CHECK_EQ_I64(test, agebox_lock(&kit->box, core_str_from_cstr(agebox_kit_plain), &openers, &room), AGEBOX_WRONG_CALL);
    CHECK_EQ_U64(test, simproc_starts(&kit->world, "/sim/age"), 0);
    CHECK_EQ_U64(test, kit->program_closes, 1);
}

static void t_a_program_that_cannot_be_read_is_refused(ctest_t *test) {
    agebox_kit_state *kit = agebox_kit_begin(0);
    kit->open_error = ENOENT;
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OTHER_PROGRAM);
    kit = agebox_kit_begin(0);
    kit->read_error = EIO;
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OTHER_PROGRAM);
    CHECK_EQ_U64(test, kit->program_closes, 1);
    kit = agebox_kit_begin(0);
    kit->program_size = 0;
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OTHER_PROGRAM);
    kit = agebox_kit_begin(0);
    kit->program_zeros = true;
    kit->program_size = AGEBOX_PROGRAM_BYTES + 1u;
    CHECK_EQ_I64(test, agebox_kit_init(), AGEBOX_OTHER_PROGRAM);
}

static void t_the_largest_program_is_read(ctest_t *test) {
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_config config = agebox_kit_config();
    kit->program_zeros = true;
    kit->program_size = AGEBOX_PROGRAM_BYTES;
    memcpy(config.digest, zero_program_digest, sizeof config.digest);
    CHECK_EQ_I64(test, agebox_init(&kit->box, &config), AGEBOX_OK);
    CHECK_EQ_U64(test, kit->program_closes, 1);
}

static void fill_sim_path(size_t len) {
    memcpy(long_path, "/sim/", 5);
    memset(long_path + 5, 'a', len - 5u);
    long_path[len] = '\0';
}

static void check_bad_setup_fields(ctest_t *test, agebox_kit_state *kit) {
    agebox_config config = agebox_kit_config();
    config.sys = NULL;
    CHECK_EQ_I64(test, agebox_init(&kit->box, &config), AGEBOX_WRONG_CALL);
    config = agebox_kit_config();
    config.clock.ops = NULL;
    CHECK_EQ_I64(test, agebox_init(&kit->box, &config), AGEBOX_WRONG_CALL);
    config = agebox_kit_config();
    config.pause = NULL;
    CHECK_EQ_I64(test, agebox_init(&kit->box, &config), AGEBOX_WRONG_CALL);
    CHECK_EQ_I64(test, agebox_init(NULL, &config), AGEBOX_WRONG_CALL);
    CHECK_EQ_I64(test, agebox_init(&kit->box, NULL), AGEBOX_WRONG_CALL);
}

static void t_a_setup_with_a_hole_is_refused(ctest_t *test) {
    agebox_kit_state *kit = agebox_kit_begin(0);
    agebox_config config;
    check_bad_setup_fields(test, kit);
    config = agebox_kit_config();
    config.program = "age";
    CHECK_EQ_I64(test, agebox_init(&kit->box, &config), AGEBOX_WRONG_CALL);
    config = agebox_kit_config();
    config.own_opener = "key";
    CHECK_EQ_I64(test, agebox_init(&kit->box, &config), AGEBOX_WRONG_CALL);
    config = agebox_kit_config();
    config.folder = "";
    CHECK_EQ_I64(test, agebox_init(&kit->box, &config), AGEBOX_WRONG_CALL);
    fill_sim_path(AGEBOX_PATH_BYTES);
    config = agebox_kit_config();
    config.program = long_path;
    CHECK_EQ_I64(test, agebox_init(&kit->box, &config), AGEBOX_WRONG_CALL);
    fill_sim_path(AGEBOX_PATH_BYTES - 1u);
    config.program = long_path;
    CHECK_EQ_I64(test, agebox_init(&kit->box, &config), AGEBOX_OK);
}

CTEST_SUITE("agebox_init",
            {"the_right_program_is_taken", t_the_right_program_is_taken},
            {"another_program_file_is_refused", t_another_program_file_is_refused},
            {"a_program_that_cannot_be_read_is_refused", t_a_program_that_cannot_be_read_is_refused},
            {"the_largest_program_is_read", t_the_largest_program_is_read},
            {"a_setup_with_a_hole_is_refused", t_a_setup_with_a_hole_is_refused})
