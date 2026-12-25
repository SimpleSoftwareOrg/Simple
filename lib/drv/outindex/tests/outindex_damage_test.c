#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/outindex/tests/outindex_kit.h"

enum { STORY_KEYS = 6, STORY_ROWS = OUTINDEX_FIXED_ROWS + 10, STORY_BYTES = STORY_ROWS * OUTKIT_ROW_BYTES, HOUR = 496005, STEPS_MOST = 200 };

enum { SLOT = 3, PROJECT = 8, USED_S = 1785600000, DROPPED = 2, LIVE = OUTINDEX_FIXED_ROWS + 1 };

static uint8_t story[STORY_BYTES + 3 * OUTKIT_ROW_BYTES];
static uint8_t changed[STORY_BYTES + 3 * OUTKIT_ROW_BYTES];

static outindex_slot slots[OUTINDEX_SLOTS];

static const size_t row_of_key[STORY_KEYS] = {0, 1, 2, 3, 4, 8};
static const size_t gone_row = 5;
static const size_t slot_row = 7;

static outindex_slot story_slot(void) {
    return (outindex_slot){.project = PROJECT, .engine = outkit_digest(70), .tree = outkit_digest(71), .modes = 3, .trust_group = 2, .used_s = USED_S};
}

static bool write_slot(size_t process) {
    const outindex_slot slot = story_slot();
    outindex_slot before;
    if (outindex_slot_take(outkit_index(process), SLOT, &before) != OUTINDEX_OK) return false;
    return outindex_slot_write(outkit_index(process), &slot) == OUTINDEX_OK && outindex_slot_leave(outkit_index(process)) == OUTINDEX_OK;
}

static bool tell_story(void) {
    const outindex_digest dropped = outkit_digest(DROPPED);
    const outindex_digest used = outkit_digest(1);
    outkit_reset();
    bool good = outkit_open(0) == OUTINDEX_OK;
    for (uint64_t number = 0; number < 5u; number++) good = outkit_add(0, number) == OUTINDEX_OK && good;
    good = outindex_drop(outkit_index(0), &dropped, 1) == OUTINDEX_OK && good;
    good = outindex_use(outkit_index(0), &used, 1, HOUR) == OUTINDEX_OK && good;
    good = write_slot(0) && outkit_add(0, 5) == OUTINDEX_OK && outindex_use(outkit_index(0), &used, 1, HOUR + 1) == OUTINDEX_OK && good;
    return good && outkit_read("index", story, sizeof story) == STORY_BYTES;
}

static bool knows_key(size_t process, uint64_t number, size_t rows) {
    const bool gone = number == DROPPED && rows > gone_row;
    return outkit_finds(process, number) == (row_of_key[number] < rows && !gone);
}

static bool knows_slot(size_t process, size_t rows) {
    const outindex_slot wanted = rows > slot_row ? story_slot() : (outindex_slot){0};
    if (outindex_slots(outkit_index(process), slots) != OUTINDEX_OK) return false;
    const outindex_slot *found = &slots[SLOT];
    return found->project == wanted.project && found->used_s == wanted.used_s && found->modes == wanted.modes &&
           found->trust_group == wanted.trust_group && memcmp(&found->tree, &wanted.tree, sizeof wanted.tree) == 0;
}

static bool knows(size_t process, size_t rows) {
    for (uint64_t number = 0; number < STORY_KEYS; number++) {
        if (!knows_key(process, number, rows)) return false;
    }
    return knows_slot(process, rows);
}

static size_t live_after(size_t whole) {
    size_t rows = OUTINDEX_FIXED_ROWS;
    for (uint64_t number = 0; number < STORY_KEYS; number++) {
        const bool gone = number == DROPPED && whole > OUTINDEX_FIXED_ROWS + gone_row;
        rows += OUTINDEX_FIXED_ROWS + row_of_key[number] < whole && !gone ? 1u : 0u;
    }
    return rows;
}

static bool starts_with(const uint8_t *bytes, size_t count, size_t whole, size_t left) {
    const size_t rows = whole > OUTINDEX_FIXED_ROWS ? whole - OUTINDEX_FIXED_ROWS : 0u;
    outkit_die(0);
    outkit_die(1);
    if (!outkit_write("index", bytes, count) || outkit_open(0) != OUTINDEX_OK || !knows(0, rows)) return false;
    if (outkit_size("index") != left * OUTKIT_ROW_BYTES || outkit_add(0, 90) != OUTINDEX_OK) return false;
    return outkit_open(1) == OUTINDEX_OK && knows(1, rows) && outkit_finds(1, 90);
}

static void t_a_torn_end_costs_only_work(ctest_t *test) {
    CHECK(test, tell_story());
    for (size_t bytes = 0; bytes <= STORY_BYTES; bytes++) {
        const size_t whole = bytes / OUTKIT_ROW_BYTES;
        if (!starts_with(story, bytes, whole, whole > 0u ? whole : live_after(0))) CHECK_EQ_U64(test, bytes, STORY_BYTES + 1);
    }
}

static void t_a_changed_byte_ends_the_reading_there(ctest_t *test) {
    CHECK(test, tell_story());
    for (size_t place = 0; place < STORY_BYTES; place++) {
        memcpy(changed, story, sizeof changed);
        changed[place] ^= 0x10u;
        const size_t whole = place / OUTKIT_ROW_BYTES;
        if (!starts_with(changed, STORY_BYTES, whole, live_after(whole))) CHECK_EQ_U64(test, place, STORY_BYTES + 1);
    }
}

static void t_empty_and_foreign_rows_are_cut(ctest_t *test) {
    CHECK(test, tell_story());
    memcpy(changed, story, sizeof changed);
    memset(changed + STORY_BYTES, 0, 3 * OUTKIT_ROW_BYTES);
    CHECK(test, starts_with(changed, sizeof changed, STORY_ROWS, live_after(STORY_ROWS)));
    memcpy(changed + STORY_BYTES, story, OUTKIT_ROW_BYTES);
    CHECK(test, starts_with(changed, sizeof changed, STORY_ROWS, live_after(STORY_ROWS)));
    CHECK(test, starts_with(story + OUTKIT_ROW_BYTES, STORY_BYTES - OUTKIT_ROW_BYTES, 0, live_after(0)));
}

static outindex_rc look_again(size_t process) {
    const outindex_rc said = outindex_hold(outkit_index(process));
    outindex_release(outkit_index(process));
    return said;
}

static void t_a_running_process_cuts_a_torn_end_too(ctest_t *test) {
    CHECK(test, tell_story());
    CHECK_EQ_I64(test, outkit_open(1), OUTINDEX_OK);
    memcpy(changed, story, sizeof changed);
    CHECK(test, outkit_write("index", changed, STORY_BYTES + 50));
    CHECK_EQ_I64(test, outkit_add(1, 90), OUTINDEX_OK);
    CHECK_EQ_I64(test, look_again(0), OUTINDEX_OK);
    CHECK(test, knows(0, STORY_ROWS) && outkit_finds(0, 90));
}

static void t_a_removed_file_is_begun_anew(ctest_t *test) {
    CHECK(test, tell_story());
    CHECK_EQ_I64(test, simfs_remove(outkit_disk(), core_str_from_cstr("index")), PORTS_KFS_OK);
    CHECK_EQ_I64(test, outkit_add(0, 90), OUTINDEX_OK);
    CHECK(test, knows(0, 0) && outkit_finds(0, 90));
    CHECK_EQ_U64(test, outkit_size("index"), LIVE * OUTKIT_ROW_BYTES);
}

static outindex_rc use(size_t process, uint64_t number, uint32_t hour) {
    const outindex_digest key = outkit_digest(number);
    return outindex_use(outkit_index(process), &key, 1, hour);
}

static bool fill_to_the_half(void) {
    outkit_reset();
    bool good = outkit_open(0) == OUTINDEX_OK && outkit_add(0, 5) == OUTINDEX_OK && write_slot(0) && outkit_open(1) == OUTINDEX_OK;
    for (uint32_t row = LIVE + 1; row < 2 * LIVE; row++) good = use(0, 5, HOUR + row) == OUTINDEX_OK && good;
    return good && outkit_size("index") == (size_t)2 * LIVE * OUTKIT_ROW_BYTES;
}

static void t_more_than_half_out_of_date_is_written_anew(ctest_t *test) {
    CHECK(test, fill_to_the_half());
    CHECK_EQ_I64(test, use(0, 5, HOUR + 100), OUTINDEX_OK);
    CHECK_EQ_U64(test, outkit_size("index"), LIVE * OUTKIT_ROW_BYTES);
    CHECK_EQ_I64(test, outkit_add(0, 6), OUTINDEX_OK);
    CHECK_EQ_I64(test, look_again(1), OUTINDEX_OK);
    CHECK(test, outkit_finds(1, 5) && outkit_finds(1, 6) && knows_slot(1, STORY_ROWS));
    CHECK_EQ_I64(test, outkit_add(1, 7), OUTINDEX_OK);
    CHECK_EQ_I64(test, look_again(0), OUTINDEX_OK);
    CHECK(test, outkit_finds(0, 5) && outkit_finds(0, 6) && outkit_finds(0, 7));
}

static bool write_anew_with_other_keys(void) {
    const outindex_digest dropped = outkit_digest(6);
    const size_t bytes = (size_t)(LIVE + 1) * OUTKIT_ROW_BYTES;
    bool good = outindex_drop(outkit_index(0), &dropped, 1) == OUTINDEX_OK && outkit_add(0, 7) == OUTINDEX_OK;
    for (uint32_t row = 101; row < STEPS_MOST && outkit_size("index") > bytes; row++) good = use(0, 5, HOUR + row) == OUTINDEX_OK && good;
    return good && outkit_size("index") == bytes;
}

static void t_two_new_files_in_one_millisecond_are_two(ctest_t *test) {
    CHECK(test, fill_to_the_half());
    outkit_stop_clock();
    const uint64_t before = outkit_now();
    CHECK_EQ_I64(test, use(0, 5, HOUR + 100), OUTINDEX_OK);
    CHECK_EQ_U64(test, outkit_size("index"), LIVE * OUTKIT_ROW_BYTES);
    CHECK_EQ_I64(test, outkit_add(0, 6), OUTINDEX_OK);
    CHECK_EQ_I64(test, look_again(1), OUTINDEX_OK);
    CHECK(test, outkit_finds(1, 6));
    CHECK(test, write_anew_with_other_keys());
    CHECK_EQ_I64(test, look_again(1), OUTINDEX_OK);
    CHECK_EQ_U64(test, outkit_now(), before);
    CHECK(test, outkit_finds(1, 7) && !outkit_finds(1, 6));
}

static void t_without_room_the_old_file_stays(ctest_t *test) {
    CHECK(test, fill_to_the_half());
    CHECK(test, outkit_fault(SIMFS_FAULT_NO_SPACE, (uint64_t)(2 * LIVE + 1) * OUTKIT_ROW_BYTES));
    CHECK_EQ_I64(test, use(0, 5, HOUR + 100), OUTINDEX_OK);
    CHECK_EQ_I64(test, outkit_add(0, 6), OUTINDEX_NO_ROOM);
    CHECK(test, !outkit_finds(0, 6) && outkit_finds(0, 5));
    CHECK(test, outkit_fault(SIMFS_FAULT_NONE, 0));
    CHECK_EQ_I64(test, outkit_add(0, 6), OUTINDEX_OK);
    CHECK_EQ_I64(test, look_again(1), OUTINDEX_OK);
    CHECK(test, outkit_finds(1, 5) && outkit_finds(1, 6));
}

static void t_after_a_torn_write_the_same_process_goes_on(ctest_t *test) {
    CHECK(test, tell_story());
    CHECK_EQ_I64(test, outkit_open(1), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_hold(outkit_index(0)), OUTINDEX_OK);
    CHECK(test, outkit_fault(SIMFS_FAULT_TORN_APPEND, 60));
    CHECK_EQ_I64(test, outkit_add(0, 90), OUTINDEX_FAILED);
    CHECK_EQ_I64(test, outkit_add(0, 91), OUTINDEX_OK);
    outindex_release(outkit_index(0));
    CHECK_EQ_I64(test, look_again(1), OUTINDEX_OK);
    CHECK(test, knows(1, STORY_ROWS) && !outkit_finds(1, 90) && outkit_finds(1, 91));
}

static bool same_memory(void) {
    const outindex *one = outkit_index(0);
    const outindex *other = outkit_index(1);
    if (look_again(0) != OUTINDEX_OK || look_again(1) != OUTINDEX_OK || one->count != other->count) return false;
    return memcmp(&one->rows[1], &other->rows[1], (OUTINDEX_SLOTS + one->count) * sizeof one->rows[0]) == 0;
}

static bool damage_row(size_t row) {
    memcpy(changed, story, sizeof changed);
    changed[row * OUTKIT_ROW_BYTES + 60u] ^= 1u;
    return tell_story() && outkit_write("index", changed, STORY_BYTES);
}

static bool work_after_the_cut(size_t more) {
    outindex_result other = outkit_result(1);
    const outindex_digest dropped = outkit_digest(0);
    outindex_slot slot;
    other.digest = outkit_digest(777);
    bool good = outkit_open(1) == OUTINDEX_OK && outindex_add(outkit_index(1), &other, 1) == OUTINDEX_OK;
    good = good && outindex_drop(outkit_index(1), &dropped, 1) == OUTINDEX_OK && outindex_slot_take(outkit_index(1), SLOT, &slot) == OUTINDEX_OK;
    slot = story_slot();
    slot.used_s++;
    good = good && outindex_slot_write(outkit_index(1), &slot) == OUTINDEX_OK && outindex_slot_leave(outkit_index(1)) == OUTINDEX_OK;
    for (size_t number = 0; number < more; number++) good = good && outkit_add(1, 100u + number) == OUTINDEX_OK;
    return good;
}

static bool living_one_follows(size_t row, size_t more) {
    if (!damage_row(row) || !outkit_finds(0, 1) || !work_after_the_cut(more)) return false;
    if (!same_memory() || outkit_finds(0, 1) || outkit_finds(0, 0)) return false;
    return use(0, 1, HOUR + 9) == OUTINDEX_OK && same_memory();
}

static void t_a_living_process_reads_all_again_after_a_cut(ctest_t *test) {
    CHECK(test, tell_story());
    for (size_t row = 0; row < STORY_ROWS; row++) {
        for (size_t more = 0; more < STORY_ROWS; more++) CHECK(test, living_one_follows(row, more));
    }
}

static void t_a_cut_works_without_room_for_a_second_file(ctest_t *test) {
    CHECK(test, tell_story() && damage_row(OUTINDEX_FIXED_ROWS + 3));
    CHECK(test, outkit_fault(SIMFS_FAULT_NO_SPACE, STORY_BYTES));
    CHECK_EQ_I64(test, outkit_open(1), OUTINDEX_OK);
    CHECK(test, knows(1, 3) && same_memory());
}

static void t_a_cut_without_any_room_forgets_all(ctest_t *test) {
    CHECK(test, tell_story() && damage_row(OUTINDEX_FIXED_ROWS + 3));
    CHECK(test, outkit_fault(SIMFS_FAULT_NO_SPACE, OUTKIT_ROW_BYTES));
    CHECK_EQ_I64(test, outkit_open(1), OUTINDEX_NO_ROOM);
    CHECK(test, outkit_fault(SIMFS_FAULT_NONE, 0));
    CHECK_EQ_I64(test, outkit_open(1), OUTINDEX_OK);
    CHECK(test, knows(1, 0) && same_memory());
}

static void t_a_disk_that_does_not_answer_leaves_the_memory_empty(ctest_t *test) {
    CHECK(test, tell_story() && outindex_hold(outkit_index(0)) == OUTINDEX_OK);
    CHECK(test, outkit_fault(SIMFS_FAULT_DIE, 1));
    CHECK_EQ_I64(test, outkit_add(0, 90), OUTINDEX_FAILED);
    CHECK_EQ_U64(test, outindex_count(outkit_index(0)), 0);
    CHECK(test, simfs_revive(outkit_disk()));
    CHECK_EQ_I64(test, outkit_add(0, 91), OUTINDEX_OK);
    outindex_release(outkit_index(0));
    CHECK_EQ_I64(test, outkit_open(1), OUTINDEX_OK);
    CHECK(test, same_memory() && knows(0, STORY_ROWS));
    CHECK(test, !outkit_finds(0, 90) && outkit_finds(0, 91));
}

static void t_a_torn_write_that_cannot_be_cut_is_cut_by_the_next_call(ctest_t *test) {
    CHECK(test, tell_story() && outindex_hold(outkit_index(0)) == OUTINDEX_OK);
    CHECK(test, outkit_fault(SIMFS_FAULT_TORN_APPEND, 60) && outkit_fault(SIMFS_FAULT_FSYNC_IO, 1));
    CHECK_EQ_I64(test, outkit_add(0, 90), OUTINDEX_FAILED);
    CHECK_EQ_U64(test, outkit_size("index"), STORY_BYTES + 60);
    CHECK_EQ_I64(test, outkit_add(0, 91), OUTINDEX_OK);
    outindex_release(outkit_index(0));
    CHECK_EQ_I64(test, outkit_open(1), OUTINDEX_OK);
    CHECK(test, same_memory() && knows(1, STORY_ROWS));
    CHECK(test, !outkit_finds(1, 90) && outkit_finds(1, 91));
}

static uint32_t work_until_death(void) {
    uint32_t kept = 0;
    if (outkit_open(0) != OUTINDEX_OK) return 0;
    for (uint32_t number = 0; number < STORY_KEYS; number++) {
        if (outkit_add(0, number) == OUTINDEX_OK) kept = number + 1u;
        for (uint32_t hour = 0; hour < STORY_KEYS; hour++) (void)use(0, number, HOUR + hour);
    }
    return kept;
}

static bool survives(uint32_t kept) {
    outkit_die(0);
    if (!simfs_revive(outkit_disk()) || outkit_open(1) != OUTINDEX_OK) return false;
    for (uint32_t number = 0; number < kept; number++) {
        if (!outkit_finds(1, number)) return false;
    }
    if (outindex_count(outkit_index(1)) > kept + 1u) return false;
    return outkit_add(1, 90) == OUTINDEX_OK && outkit_open(2) == OUTINDEX_OK && outkit_finds(2, 90) && (kept == 0u || outkit_finds(2, 0));
}

static void t_a_stop_at_every_file_step_loses_nothing_that_was_said(ctest_t *test) {
    uint32_t kept = 0;
    uint64_t step = 0;
    while (kept < STORY_KEYS && step < STEPS_MOST) {
        step++;
        outkit_reset();
        CHECK(test, outkit_fault(SIMFS_FAULT_DIE, step));
        kept = work_until_death();
        if (!survives(kept)) CHECK_EQ_U64(test, step, 0);
    }
    CHECK(test, step > 50u && step < STEPS_MOST);
}

static void t_a_new_start_forgets_what_the_memory_held(ctest_t *test) {
    for (uint64_t generation = 0; generation < 3u; generation++) {
        const outindex_row head = outkit_head(generation);
        CHECK(test, tell_story());
        memcpy(changed, &head, sizeof head);
        CHECK(test, outkit_write("index", changed, sizeof head));
        outkit_die(0);
        CHECK_EQ_I64(test, outkit_open(0), OUTINDEX_OK);
        CHECK(test, knows(0, 0) && outindex_count(outkit_index(0)) == 0u);
        CHECK(test, outkit_add(0, 90) == OUTINDEX_OK && outkit_open(1) == OUTINDEX_OK && outkit_finds(1, 90));
    }
}

CTEST_SUITE("outindex_damage", {"a_torn_end_costs_only_work", t_a_torn_end_costs_only_work},
            {"a_changed_byte_ends_the_reading_there", t_a_changed_byte_ends_the_reading_there},
            {"empty_and_foreign_rows_are_cut", t_empty_and_foreign_rows_are_cut},
            {"a_running_process_cuts_a_torn_end_too", t_a_running_process_cuts_a_torn_end_too},
            {"a_living_process_reads_all_again_after_a_cut", t_a_living_process_reads_all_again_after_a_cut},
            {"a_cut_works_without_room_for_a_second_file", t_a_cut_works_without_room_for_a_second_file},
            {"a_cut_without_any_room_forgets_all", t_a_cut_without_any_room_forgets_all},
            {"a_disk_that_does_not_answer_leaves_the_memory_empty", t_a_disk_that_does_not_answer_leaves_the_memory_empty},
            {"a_torn_write_that_cannot_be_cut_is_cut_by_the_next_call", t_a_torn_write_that_cannot_be_cut_is_cut_by_the_next_call},
            {"a_removed_file_is_begun_anew", t_a_removed_file_is_begun_anew},
            {"a_new_start_forgets_what_the_memory_held", t_a_new_start_forgets_what_the_memory_held},
            {"more_than_half_out_of_date_is_written_anew", t_more_than_half_out_of_date_is_written_anew},
            {"two_new_files_in_one_millisecond_are_two", t_two_new_files_in_one_millisecond_are_two},
            {"without_room_the_old_file_stays", t_without_room_the_old_file_stays},
            {"after_a_torn_write_the_same_process_goes_on", t_after_a_torn_write_the_same_process_goes_on},
            {"a_stop_at_every_file_step_loses_nothing_that_was_said", t_a_stop_at_every_file_step_loses_nothing_that_was_said})
