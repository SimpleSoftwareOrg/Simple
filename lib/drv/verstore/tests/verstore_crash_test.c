#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/drv/verstore/tests/verstore_kit.h"

enum { STEPS_MOST = 100, SECOND_KILLS = 12, ROUNDS = 12, OLD = 0, NEW = 1, OPEN_STEPS = 6, TABLE_STEPS = 4 };

typedef struct story {
    size_t promised;
    uint64_t next_kill;
    uint32_t kills;
    bool finished;
} story;

static verbench bench;
static story tale;

static bool is_dead(void) {
    uint64_t room = 0;
    return simfs_free_bytes(&bench.disk, &room) != PORTS_KFS_OK;
}

static void arm(uint64_t step) {
    if (step > 0u) (void)verbench_fault(&bench, SIMFS_FAULT_DIE, step);
}

static bool change(size_t current, size_t kept) {
    const bool done = verbench_change(&bench, current, kept) == VERSTORE_OK;
    if (done) tale.promised = current;
    return done;
}

static void go_on(void) {
    const size_t current = verbench_current(&bench);
    verstore_note note;
    if (current == VERBENCH_NONE && (verbench_put(&bench, OLD) != VERSTORE_OK || !change(OLD, VERBENCH_NONE))) return;
    if (current != NEW && !change(NEW, OLD) && (verbench_put(&bench, NEW) != VERSTORE_OK || !change(NEW, OLD))) return;
    note = verbench_note(&bench, VERSTORE_FREEZE, VERBENCH_NONE);
    tale.finished = verstore_refuse(&bench.store, &note) == VERSTORE_OK;
}

static bool journal_is_complete(void) {
    const uint64_t number = bench.store.book.number;
    const size_t lines = verbench_lines(&bench, "");
    const core_str_t text = core_str_from_cstr(verbench_journal(&bench));
    if (verstore_line_waits(&bench.store) || verbench_lines(&bench, " change done 7 ") != number) return false;
    return text.len == 0u ? number == 0u : text.ptr[text.len - 1u] == '\n' && lines >= number;
}

static bool is_sound(void) {
    const size_t current = verbench_current(&bench);
    if (!journal_is_complete()) return false;
    if (current == VERBENCH_NONE) return tale.promised == VERBENCH_NONE && verstore_text(&bench.store).len == 0u;
    return verbench_starts(&bench, current) && (tale.promised != NEW || current == NEW);
}

static bool recover(void) {
    while (is_dead()) {
        if (!simfs_revive(&bench.disk)) return false;
        tale.kills++;
        arm(tale.next_kill);
        tale.next_kill = 0;
        if (!verbench_again(&bench) && !is_dead()) return false;
        if (!is_dead() && !is_sound()) return false;
    }
    return true;
}

static bool tell(uint64_t step, uint64_t second) {
    tale = (story){.promised = VERBENCH_NONE, .next_kill = second};
    if (!verbench_open(&bench)) return false;
    arm(step);
    for (uint32_t round = 0; round < ROUNDS && !tale.finished; round++) {
        go_on();
        if (!recover()) return false;
    }
    return tale.finished && is_sound() && verbench_starts(&bench, NEW) && verbench_row(&bench, OLD).state == VERSTORE_WHOLE;
}

static void t_a_crash_at_every_file_step_leaves_a_version_that_starts(ctest_t *test) {
    for (uint64_t second = 0; second <= SECOND_KILLS; second++) {
        uint64_t step = 0;
        do {
            step++;
            if (!tell(step, second)) CHECK_EQ_U64(test, step * 1000u + second, 0);
        } while (tale.kills > 0u && step < STEPS_MOST);
        CHECK(test, step > 20u && step < STEPS_MOST);
    }
}

static bool die_between_table_and_line(void) {
    if (!verbench_open(&bench) || verbench_put(&bench, OLD) != VERSTORE_OK || verbench_put(&bench, NEW) != VERSTORE_OK) return false;
    if (verbench_change(&bench, OLD, VERBENCH_NONE) != VERSTORE_OK) return false;
    arm(TABLE_STEPS);
    return verbench_change(&bench, NEW, OLD) != VERSTORE_OK && simfs_revive(&bench.disk);
}

static void t_an_owed_line_waits_until_the_table_is_sure(ctest_t *test) {
    uint64_t before;
    CHECK(test, die_between_table_and_line() && verbench_lines(&bench, " change done ") == 1u);
    before = simfs_steps(&bench.disk);
    CHECK(test, verbench_again(&bench) && verbench_starts(&bench, NEW) && verbench_lines(&bench, " change done ") == 2u);
    CHECK_EQ_U64(test, simfs_steps(&bench.disk) - before, OPEN_STEPS);
    CHECK(test, die_between_table_and_line());
    arm(TABLE_STEPS);
    (void)verbench_again(&bench);
    CHECK(test, simfs_revive(&bench.disk) && verbench_lines(&bench, " change done ") == 1u);
}

CTEST_SUITE("verstore_crash",
            {"a_crash_at_every_file_step_leaves_a_version_that_starts", t_a_crash_at_every_file_step_leaves_a_version_that_starts},
            {"an_owed_line_waits_until_the_table_is_sure", t_an_owed_line_waits_until_the_table_is_sure})
