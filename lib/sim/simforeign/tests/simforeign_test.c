#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pngrows/pngrows.h"
#include "lib/sim/simforeign/simforeign.h"
#include "lib/sim/simfs/simfs.h"

static _Alignas(16) unsigned char simforeign_mem[64 * 1024];
static simfs_t simforeign_files;

static ports_foreign_err simforeign_read(simforeign *folder, ports_foreign_room *room) {
    ports_foreign port = simforeign_port(folder);
    return port.ops->read_once(port.context, core_str_from_cstr("one"), room);
}

static void t_a_file_a_missing_one_and_a_large_one(ctest_t *test) {
    unsigned char bytes[4] = {0};
    ports_foreign_room room = {.bytes = bytes, .cap = sizeof bytes};
    CHECK(test, simfs_init(&simforeign_files, (simfs_storage){simforeign_mem, sizeof simforeign_mem}, 4u, 4096u));
    simforeign folder = {.files = simfs_port(&simforeign_files)};
    CHECK_EQ_I64(test, simforeign_read(&folder, &room), PORTS_FOREIGN_E_NOT_FOUND);
    CHECK_EQ_I64(test, folder.files.ops->replace(folder.files.ctx, core_str_from_cstr("one"), (ports_bytes_t){"abc", 3u}, 0600u), PORTS_KFS_OK);
    CHECK_EQ_I64(test, simforeign_read(&folder, &room), PORTS_FOREIGN_OK);
    CHECK_EQ_MEM(test, room.bytes, room.len, "abc", 3u);
    room.cap = 2u;
    CHECK_EQ_I64(test, simforeign_read(&folder, &room), PORTS_FOREIGN_E_TOO_BIG);
    CHECK_EQ_U64(test, room.len, 0u);
}

static void t_a_planted_answer_comes_back(ctest_t *test) {
    simforeign folder = {.planted = PORTS_FOREIGN_E_NOT_PLAIN};
    ports_foreign_room room = {.len = 7u};
    CHECK_EQ_I64(test, simforeign_read(&folder, &room), PORTS_FOREIGN_E_NOT_PLAIN);
    CHECK_EQ_U64(test, room.len, 0u);
}

static void t_the_head_is_one_that_the_reader_of_pictures_takes(ctest_t *test) {
    unsigned char bytes[33];
    pngrows_info_t info = {0};
    CHECK_EQ_U64(test, simforeign_picture_head(bytes, 32u, 1280u, 800u), 0u);
    CHECK_EQ_U64(test, simforeign_picture_head(bytes, sizeof bytes, 1280u, 800u), 33u);
    CHECK_EQ_I64(test, pngrows_info(bytes, sizeof bytes, &info), PNGROWS_OK);
    CHECK_EQ_U64(test, info.width, 1280u);
    CHECK_EQ_U64(test, info.height, 800u);
}

CTEST_SUITE("simforeign",
            {"a_file_a_missing_one_and_a_large_one", t_a_file_a_missing_one_and_a_large_one},
            {"a_planted_answer_comes_back", t_a_planted_answer_comes_back},
            {"the_head_is_one_that_the_reader_of_pictures_takes", t_the_head_is_one_that_the_reader_of_pictures_takes})
