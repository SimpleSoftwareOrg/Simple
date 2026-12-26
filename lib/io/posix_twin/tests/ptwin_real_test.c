#define _POSIX_C_SOURCE 200809L
#include <fcntl.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/io/posix_twin/tests/ptwin_kit.h"

enum { PAGES = 16, VIEW_BYTES = PAGES * PTWIN_KIT_PAGE, ROUNDS = 300, WRITES = 40, MAPS_BYTES = 1 << 16 };

static struct {
    ptwin_page before;
    ptwin_page area[PAGES * PTWIN_VIEWS];
    ptwin_page after;
} room;
static uint8_t expected[VIEW_BYTES];
static uint8_t same[PTWIN_KIT_PAGE];
static char maps[MAPS_BYTES];
static ptwin twin;

static void fresh(ctest_t *test) {
    memset(&room, 0x5a, sizeof room);
    memset(expected, 0, sizeof expected);
    CHECK_EQ_I64(test, ptwin_open_real(&twin, (ptwin_area){room.area, PAGES * PTWIN_VIEWS}), PTWIN_OK);
}

static void write_true(size_t offset, uint8_t byte) {
    const ptwin_kit_write what = {.offset = offset, .len = 1, .byte = byte};
    ptwin_kit_put(ptwin_true(&twin), what);
    ptwin_kit_put(expected, what);
}

static void t_a_trial_leaves_no_trace(ctest_t *test) {
    uint64_t seed = 1571;
    fresh(test);
    for (uint32_t round = 0; round < ROUNDS; round++) {
        write_true(ptwin_kit_random(&seed, VIEW_BYTES), round & 0xffu);
        uint8_t *trial = ptwin_begin(&twin);
        CHECK_EQ_MEM(test, trial, VIEW_BYTES, expected, VIEW_BYTES);
        for (uint32_t index = 0; index < WRITES; index++) {
            ptwin_kit_put(trial, ptwin_kit_any_write(&seed, VIEW_BYTES));
        }
        CHECK(test, memcmp(trial, expected, VIEW_BYTES) != 0);
        CHECK_EQ_MEM(test, ptwin_true(&twin), VIEW_BYTES, expected, VIEW_BYTES);
        CHECK_EQ_I64(test, ptwin_forget(&twin), PTWIN_OK);
        CHECK_EQ_MEM(test, trial, VIEW_BYTES, expected, VIEW_BYTES);
        CHECK_EQ_MEM(test, ptwin_true(&twin), VIEW_BYTES, expected, VIEW_BYTES);
    }
}

static void t_the_true_view_shows_through(ctest_t *test) {
    fresh(test);
    uint8_t *trial = ptwin_begin(&twin);
    memset(trial, 7, VIEW_BYTES);
    CHECK_EQ_I64(test, ptwin_forget(&twin), PTWIN_OK);
    for (size_t page = 0; page < PAGES; page++) {
        write_true(page * PTWIN_KIT_PAGE + page, (page + 1u) & 0xffu);
    }
    CHECK_EQ_MEM(test, trial, VIEW_BYTES, expected, VIEW_BYTES);
    CHECK(test, ptwin_begin(&twin) == trial);
    CHECK_EQ_MEM(test, trial, VIEW_BYTES, expected, VIEW_BYTES);
}

static void t_a_written_page_stops_following_until_forget(ctest_t *test) {
    fresh(test);
    uint8_t *trial = ptwin_begin(&twin);
    memset(trial, 9, 1);
    write_true(1, 3);
    write_true(PTWIN_KIT_PAGE, 4);
    memset(same, 0, sizeof same);
    same[0] = 9;
    CHECK_EQ_MEM(test, trial, PTWIN_KIT_PAGE, same, PTWIN_KIT_PAGE);
    CHECK_EQ_MEM(test, trial + PTWIN_KIT_PAGE, VIEW_BYTES - PTWIN_KIT_PAGE, expected + PTWIN_KIT_PAGE, VIEW_BYTES - PTWIN_KIT_PAGE);
    CHECK_EQ_I64(test, ptwin_forget(&twin), PTWIN_OK);
    CHECK_EQ_MEM(test, trial, VIEW_BYTES, expected, VIEW_BYTES);
}

static void check_neighbours(ctest_t *test) {
    memset(same, 0x5a, sizeof same);
    CHECK_EQ_MEM(test, &room.before, sizeof room.before, same, sizeof same);
    CHECK_EQ_MEM(test, &room.after, sizeof room.after, same, sizeof same);
}

static void t_only_the_area_changes(ctest_t *test) {
    const int free_before = dup(STDERR_FILENO);
    CHECK(test, free_before >= 0 && close(free_before) == 0);
    fresh(test);
    CHECK_EQ_I64(test, dup(STDERR_FILENO), free_before);
    CHECK_EQ_MEM(test, room.area, VIEW_BYTES, expected, VIEW_BYTES);
    CHECK_EQ_MEM(test, ptwin_begin(&twin), VIEW_BYTES, expected, VIEW_BYTES);
    memset(room.area, 1, sizeof room.area);
    check_neighbours(test);
    CHECK_EQ_I64(test, ptwin_forget(&twin), PTWIN_OK);
    check_neighbours(test);
    CHECK_EQ_I64(test, ptwin_close(&twin), PTWIN_OK);
    check_neighbours(test);
}

static void t_close_gives_plain_memory_back(ctest_t *test) {
    fresh(test);
    memset(ptwin_begin(&twin), 2, VIEW_BYTES);
    memset(ptwin_true(&twin), 1, VIEW_BYTES);
    CHECK_EQ_I64(test, ptwin_close(&twin), PTWIN_OK);
    CHECK(test, ptwin_true(&twin) == NULL && ptwin_begin(&twin) == NULL);
    CHECK_EQ_MEM(test, room.area, VIEW_BYTES, expected, VIEW_BYTES);
    CHECK_EQ_MEM(test, room.area + PAGES, VIEW_BYTES, expected, VIEW_BYTES);
    memset(room.area, 1, VIEW_BYTES);
    CHECK_EQ_MEM(test, room.area + PAGES, VIEW_BYTES, expected, VIEW_BYTES);
}

static uint32_t mappings(ctest_t *test) {
    const int file = open("/proc/self/maps", O_RDONLY | O_CLOEXEC);
    uint32_t lines = 0;
    ssize_t got = 1;
    CHECK(test, file >= 0);
    while (got > 0) {
        got = read(file, maps, sizeof maps);
        for (ssize_t index = 0; index < got; index++) {
            lines += maps[index] == '\n' ? 1u : 0u;
        }
    }
    CHECK(test, got == 0 && close(file) == 0);
    return lines;
}

static void t_nothing_grows_with_the_trials(ctest_t *test) {
    uint64_t seed = 9;
    fresh(test);
    const uint32_t start = mappings(test);
    CHECK(test, start > 0);
    for (uint32_t round = 0; round < ROUNDS; round++) {
        ptwin_kit_put(ptwin_begin(&twin), ptwin_kit_any_write(&seed, VIEW_BYTES));
        CHECK_EQ_I64(test, ptwin_forget(&twin), PTWIN_OK);
    }
    CHECK_EQ_U64(test, mappings(test), start);
}

CTEST_SUITE("posix_twin_real",
            {"a_trial_leaves_no_trace", t_a_trial_leaves_no_trace},
            {"the_true_view_shows_through", t_the_true_view_shows_through},
            {"a_written_page_stops_following_until_forget", t_a_written_page_stops_following_until_forget},
            {"only_the_area_changes", t_only_the_area_changes},
            {"close_gives_plain_memory_back", t_close_gives_plain_memory_back},
            {"nothing_grows_with_the_trials", t_nothing_grows_with_the_trials})
