#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_copybook.h"
#include "lib/rt/rawfile/tests/rawfile_side.h"

enum {
    GROUPS = 4,
    KEPT = 1,
    BEGIN_STEPS = 4,
    TAKE_STEPS = 4 * GROUPS,
    SAVE_STEPS = 1 + 4 * (GROUPS - KEPT),
    ASIDE_STEPS = SAVE_STEPS + 2,
    GROUP = COPYBOOK_SMALL_BYTES
};

static copybook_source g_source;
static rawfile g_file;
static rawfile_guard g_guard;
static side_walk g_side;
static tear_state g_tear;

static bool keeps(void) {
    return side_keeps_every_byte(fixture_port(), fixture_name(), copybook_side_name());
}

static uint32_t groups_in(uint64_t end) {
    return (uint32_t)((end - RAWFILE_HEADER_BYTES) / GROUP);
}

static bool take_again(uint32_t *left) {
    rawfile_opened opened;
    if (!side_snapshot(fixture_port(), fixture_name())) return false;
    if (side_snapshot_size() > g_source.image.size) return false;
    if (memcmp(side_snapshot_bytes(), g_source.image.bytes, side_snapshot_size()) != 0) return false;
    if (copybook_open(&g_file, &g_guard, &opened) != RAWFILE_OK || !keeps()) return false;
    *left = groups_in(opened.end);
    if (copybook_take(&g_file, &g_source, *left, GROUPS) != RAWFILE_OK) return false;
    return keeps() && copybook_file_is(&g_source, g_source.image.size);
}

static bool dies_while_taking(uint64_t step, uint32_t piece, uint32_t *left) {
    rawfile_rc result = RAWFILE_OK;
    if (!copybook_begin(&g_source, &g_file, &g_guard) || !fixture_fault(SIMFS_FAULT_DIE, step)) return false;
    for (uint32_t from = 0; from < GROUPS && result == RAWFILE_OK; from += piece) {
        result = copybook_take(&g_file, &g_source, from, from + piece);
    }
    if (result != RAWFILE_IO || rawfile_is_open(&g_file)) return false;
    return simfs_revive(fixture_fs()) && take_again(left);
}

static bool dies_while_beginning(uint64_t step) {
    const unsigned char *header = g_source.image.bytes;
    uint32_t left = 0;
    if (!fixture_start() || !fixture_fault(SIMFS_FAULT_DIE, step)) return false;
    if (rawfile_begin_copy(fixture_port(), fixture_name(), header, RAWFILE_HEADER_BYTES) != RAWFILE_IO) return false;
    if (!simfs_revive(fixture_fs()) || fixture_exists(fixture_name()) != (step == BEGIN_STEPS)) return false;
    if (step == BEGIN_STEPS) return take_again(&left) && left == 0;
    return rawfile_begin_copy(fixture_port(), fixture_name(), header, RAWFILE_HEADER_BYTES) == RAWFILE_OK;
}

static bool open_whole(void) {
    rawfile_opened opened;
    if (!copybook_put(&g_source, g_source.image.size) || !side_snapshot(fixture_port(), fixture_name())) return false;
    return copybook_open(&g_file, &g_guard, &opened) == RAWFILE_OK;
}

static bool aside_again(uint64_t whole_ends) {
    rawfile_opened opened;
    uint64_t records = 0;
    if (!keeps() || copybook_open(&g_file, &g_guard, &opened) != RAWFILE_OK || opened.torn_bytes != 0) return false;
    if (opened.end != whole_ends || !keeps()) return false;
    if (copybook_aside(&g_file, copybook_end(&g_source, KEPT), &records) != RAWFILE_OK) return false;
    return keeps() && copybook_file_is(&g_source, copybook_end(&g_source, KEPT));
}

static bool dies_while_putting_aside(uint64_t step) {
    uint64_t records = 0;
    uint64_t end = step == ASIDE_STEPS ? copybook_end(&g_source, KEPT) : g_source.image.size;
    rawfile_rc expected = step <= SAVE_STEPS ? RAWFILE_UNSAVED : RAWFILE_IO;
    uint64_t whole = step < 2 ? 0 : (step - 2u) / 4u;
    if (!open_whole() || !fixture_fault(SIMFS_FAULT_DIE, step)) return false;
    if (copybook_aside(&g_file, copybook_end(&g_source, KEPT), &records) != expected) return false;
    if (records != whole) return false;
    return simfs_revive(fixture_fs()) && aside_again(end);
}

static void t_a_death_at_every_file_step(ctest_t *test) {
    uint32_t right = 0;
    uint32_t left = 0;
    CHECK(test, copybook_small(&g_source, GROUPS));
    for (uint64_t step = 1; step <= BEGIN_STEPS; step++) right += dies_while_beginning(step);
    CHECK_EQ_U64(test, right, BEGIN_STEPS);
    right = 0;
    for (uint64_t step = 1; step <= TAKE_STEPS; step++) {
        right += dies_while_taking(step, 1, &left) && left == step / 4u;
        right += dies_while_taking(step, GROUPS, &left) && left == step / 4u;
    }
    CHECK_EQ_U64(test, right, 2 * TAKE_STEPS);
    right = 0;
    for (uint64_t step = 1; step <= ASIDE_STEPS; step++) right += dies_while_putting_aside(step);
    CHECK_EQ_U64(test, right, ASIDE_STEPS);
}

static void t_the_steps_are_all_there_are(ctest_t *test) {
    uint64_t records = 0;
    uint64_t steps;
    CHECK(test, copybook_small(&g_source, GROUPS) && copybook_begin(&g_source, &g_file, &g_guard));
    steps = simfs_steps(fixture_fs());
    CHECK_EQ_U64(test, steps, BEGIN_STEPS);
    CHECK_EQ_U64(test, copybook_take(&g_file, &g_source, 0, GROUPS), RAWFILE_OK);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()) - steps, TAKE_STEPS);
    CHECK(test, open_whole());
    steps = simfs_steps(fixture_fs());
    CHECK_EQ_U64(test, copybook_aside(&g_file, copybook_end(&g_source, KEPT), &records), RAWFILE_OK);
    CHECK_EQ_U64(test, simfs_steps(fixture_fs()) - steps, ASIDE_STEPS);
}

static ports_kfs_t torn_port(uint32_t append, uint32_t bytes) {
    simfs_fault_t tear = {SIMFS_FAULT_TORN_APPEND, bytes};
    simfs_fault_t die = {SIMFS_FAULT_DIE, 2};
    return tear_port(&g_tear, append, tear, die);
}

static bool take_torn(uint32_t append, uint32_t bytes) {
    uint32_t left = 0;
    if (!copybook_begin(&g_source, &g_file, &g_guard)) return false;
    g_file.files = torn_port(append, bytes);
    if (copybook_take(&g_file, &g_source, 0, GROUPS) != RAWFILE_IO) return false;
    return simfs_revive(fixture_fs()) && take_again(&left) && left == (append - 1u) / 2u;
}

static void t_an_append_torn_at_every_byte_while_taking(ctest_t *test) {
    uint32_t right = 0;
    CHECK(test, copybook_small(&g_source, GROUPS));
    for (uint32_t bytes = 0; bytes < FIXTURE_EVENT_BYTES; bytes++) right += take_torn(3, bytes);
    CHECK_EQ_U64(test, right, FIXTURE_EVENT_BYTES);
    for (uint32_t bytes = 0; bytes < RAWFILE_COMMIT_BYTES; bytes++) right += take_torn(4, bytes);
    CHECK_EQ_U64(test, right, GROUP);
}

static bool aside_torn(uint32_t append, uint32_t bytes) {
    uint64_t records = 0;
    if (!open_whole()) return false;
    g_file.files = torn_port(append, bytes);
    if (copybook_aside(&g_file, copybook_end(&g_source, KEPT), &records) != RAWFILE_UNSAVED || records != 1) return false;
    if (!simfs_revive(fixture_fs()) || !aside_again(g_source.image.size)) return false;
    if (!side_read(fixture_port(), copybook_side_name(), &g_side)) return false;
    return g_side.count == GROUPS && g_side.skipped == bytes + (append == 4u ? SIDE_HEAD_BYTES : 0u);
}

static void t_a_side_record_torn_at_every_byte(ctest_t *test) {
    uint32_t right = 0;
    CHECK(test, copybook_small(&g_source, GROUPS));
    for (uint32_t bytes = 0; bytes < SIDE_HEAD_BYTES; bytes++) right += aside_torn(3, bytes);
    CHECK_EQ_U64(test, right, SIDE_HEAD_BYTES);
    for (uint32_t bytes = 0; bytes < GROUP; bytes++) right += aside_torn(4, bytes);
    CHECK_EQ_U64(test, right, SIDE_HEAD_BYTES + GROUP);
}

CTEST_SUITE("rawfile_copy_crash",
            {"a_death_at_every_file_step", t_a_death_at_every_file_step},
            {"the_steps_are_all_there_are", t_the_steps_are_all_there_are},
            {"an_append_torn_at_every_byte_while_taking", t_an_append_torn_at_every_byte_while_taking},
            {"a_side_record_torn_at_every_byte", t_a_side_record_torn_at_every_byte})
