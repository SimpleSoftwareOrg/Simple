#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evsaved/tests/evsaved_kit.h"

enum { KEY = 1, OTHER_KEY = 2, THIRD_KEY = 3, SAVE_STEPS = 8 };

static bool saved_once(evsaved *saved) {
    evsaved_head found;
    if (!evsaved_kit_start() || evsaved_kit_look(saved, KEY, &found) != EVSAVED_NONE) return false;
    return evsaved_kit_save(saved, 1, KEY) == EVSAVED_OK;
}

static uint64_t group_found(uint32_t key_first) {
    evsaved saved;
    evsaved_head found;
    if (evsaved_kit_look(&saved, key_first, &found) != EVSAVED_OK) return 0;
    return evsaved_kit_holds_three(&saved) ? found.group : 0u;
}

static void t_two_files_take_turns(ctest_t *test) {
    evsaved saved;
    evsaved_head found;
    CHECK(test, saved_once(&saved));
    CHECK_EQ_U64(test, evsaved_kit_group_in(0), 1);
    CHECK_EQ_U64(test, evsaved_kit_save(&saved, 2, KEY), EVSAVED_OK);
    CHECK_EQ_U64(test, group_found(KEY), 2);
    CHECK_EQ_U64(test, evsaved_kit_save(&saved, 3, KEY), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_kit_group_in(0), 3);
    CHECK_EQ_U64(test, evsaved_kit_group_in(1), 2);
    CHECK_EQ_U64(test, group_found(KEY), 3);
    CHECK_EQ_U64(test, evsaved_kit_load(0), EVSAVED_KIT_THREE_BYTES);
    evsaved_kit_image()[200] ^= 0x01u;
    CHECK(test, evsaved_kit_store(0, EVSAVED_KIT_THREE_BYTES));
    CHECK_EQ_U64(test, evsaved_kit_look(&saved, KEY, &found), EVSAVED_OK);
    CHECK_EQ_U64(test, found.group, 2);
    CHECK_EQ_U64(test, evsaved_kit_save(&saved, 4, KEY), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_kit_group_in(0), 4);
    CHECK_EQ_U64(test, evsaved_kit_group_in(1), 2);
}

static void t_a_new_reader_writes_beside_the_good_one(ctest_t *test) {
    evsaved saved;
    evsaved_head found;
    CHECK(test, saved_once(&saved));
    for (uint64_t group = 2; group < 5u; group++) {
        CHECK_EQ_U64(test, evsaved_kit_look(&saved, KEY, &found), EVSAVED_OK);
        CHECK_EQ_U64(test, evsaved_kit_save(&saved, group, KEY), EVSAVED_OK);
        CHECK_EQ_U64(test, evsaved_kit_group_in((group - 1u) & 1u), group);
        CHECK_EQ_U64(test, evsaved_kit_group_in(group & 1u), group - 1u);
    }
}

static void t_a_death_at_every_file_step_leaves_the_older_one_usable(ctest_t *test) {
    evsaved saved;
    uint64_t before;
    CHECK(test, saved_once(&saved));
    before = simfs_steps(evsaved_kit_disk());
    CHECK_EQ_U64(test, evsaved_kit_save(&saved, 2, KEY), EVSAVED_OK);
    CHECK_EQ_U64(test, simfs_steps(evsaved_kit_disk()) - before, SAVE_STEPS);
    for (uint64_t step = 1; step <= SAVE_STEPS; step++) {
        CHECK(test, saved_once(&saved));
        CHECK(test, evsaved_kit_fault(SIMFS_FAULT_DIE, step));
        CHECK_EQ_U64(test, evsaved_kit_save(&saved, 2, KEY), EVSAVED_IO);
        CHECK(test, simfs_revive(evsaved_kit_disk()));
        CHECK_EQ_U64(test, group_found(KEY), step == SAVE_STEPS ? 2u : 1u);
    }
}

static evsaved_rc torn_at(evsaved *saved, uint64_t bytes, bool late) {
    const evsaved_input *three = evsaved_kit_three();
    evsaved_head head = evsaved_kit_head(2, EVSAVED_KIT_THREE, KEY);
    evsaved_rc result = evsaved_begin(saved, &head);
    if (!late && !evsaved_kit_fault(SIMFS_FAULT_TORN_APPEND, bytes)) return EVSAVED_ARG;
    if (result == EVSAVED_OK) result = evsaved_kit_put(saved, &three[0]);
    if (result == EVSAVED_OK) result = evsaved_kit_put(saved, &three[1]);
    if (late && !evsaved_kit_fault(SIMFS_FAULT_TORN_APPEND, bytes)) return EVSAVED_ARG;
    if (result == EVSAVED_OK) result = evsaved_kit_put(saved, &three[2]);
    return result == EVSAVED_OK ? evsaved_kit_finish(saved) : result;
}

static void t_a_torn_write_leaves_the_older_one_usable(ctest_t *test) {
    static const uint64_t EARLY[] = {0, 1, 4095};
    static const uint64_t LATE[] = {0, 1, 1255};
    evsaved saved;
    for (uint32_t index = 0; index < 6u; index++) {
        bool late = index >= 3u;
        CHECK(test, saved_once(&saved));
        CHECK_EQ_U64(test, torn_at(&saved, late ? LATE[index - 3u] : EARLY[index], late), EVSAVED_IO);
        CHECK_EQ_U64(test, group_found(KEY), 1);
        CHECK_EQ_U64(test, evsaved_kit_save(&saved, 3, KEY), EVSAVED_OK);
        CHECK_EQ_U64(test, group_found(KEY), 3);
    }
}

static void t_a_full_disk_leaves_the_older_one_usable(ctest_t *test) {
    evsaved saved;
    CHECK(test, saved_once(&saved));
    CHECK(test, evsaved_kit_fault(SIMFS_FAULT_NO_SPACE, EVSAVED_KIT_THREE_BYTES + EVSAVED_HEAD_BYTES + 100));
    CHECK_EQ_U64(test, evsaved_kit_save(&saved, 2, KEY), EVSAVED_NO_SPACE);
    CHECK_EQ_U64(test, evsaved_part(&saved, &evsaved_kit_three()[1]), EVSAVED_ARG);
    CHECK_EQ_U64(test, evsaved_end(&saved), EVSAVED_ARG);
    CHECK(test, evsaved_kit_holds_three(&saved));
    CHECK_EQ_U64(test, group_found(KEY), 1);
    CHECK(test, evsaved_kit_fault(SIMFS_FAULT_NO_SPACE, EVSAVED_KIT_THREE_BYTES + EVSAVED_HEAD_BYTES - 1));
    CHECK_EQ_U64(test, evsaved_kit_save(&saved, 2, KEY), EVSAVED_NO_SPACE);
    CHECK_EQ_U64(test, evsaved_part(&saved, &evsaved_kit_three()[0]), EVSAVED_ARG);
    CHECK_EQ_U64(test, group_found(KEY), 1);
}

static bool two_programs(void) {
    evsaved saved;
    evsaved_head found;
    if (!evsaved_kit_start() || evsaved_kit_look(&saved, KEY, &found) != EVSAVED_NONE) return false;
    if (evsaved_kit_save(&saved, 9, KEY) != EVSAVED_OK || evsaved_kit_load(0) != EVSAVED_KIT_THREE_BYTES) return false;
    if (evsaved_kit_look(&saved, OTHER_KEY, &found) != EVSAVED_NONE) return false;
    if (evsaved_kit_save(&saved, 5, OTHER_KEY) != EVSAVED_OK) return false;
    return evsaved_kit_group_in(0) == 9u && evsaved_kit_group_in(1) == 5u;
}

static void t_the_file_of_another_program(ctest_t *test) {
    evsaved saved;
    evsaved_head found;
    CHECK(test, two_programs());
    CHECK_EQ_U64(test, evsaved_kit_look(&saved, OTHER_KEY, &found), EVSAVED_OK);
    CHECK_EQ_U64(test, found.group, 5);
    CHECK_EQ_U64(test, evsaved_kit_save(&saved, 6, OTHER_KEY), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_kit_group_in(0), 6);
    CHECK_EQ_U64(test, evsaved_kit_group_in(1), 5);
    CHECK(test, two_programs());
    CHECK_EQ_U64(test, evsaved_kit_look(&saved, THIRD_KEY, &found), EVSAVED_NONE);
    CHECK_EQ_U64(test, evsaved_kit_save(&saved, 1, THIRD_KEY), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_kit_group_in(0), 9);
    CHECK_EQ_U64(test, evsaved_kit_group_in(1), 1);
}

static evsaved_rc saved_beside_a_broken_part(uint32_t key_first) {
    evsaved saved;
    evsaved_head found;
    if (!two_programs() || evsaved_kit_load(0) != EVSAVED_KIT_THREE_BYTES) return EVSAVED_ARG;
    evsaved_kit_image()[300] ^= 0x01u;
    if (!evsaved_kit_store(0, EVSAVED_KIT_THREE_BYTES)) return EVSAVED_ARG;
    if (evsaved_kit_look(&saved, key_first, &found) != EVSAVED_NONE) return EVSAVED_ARG;
    return evsaved_kit_save(&saved, 1, key_first);
}

static void t_a_broken_part_counts_only_for_its_own_key(ctest_t *test) {
    CHECK_EQ_U64(test, saved_beside_a_broken_part(KEY), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_kit_group_in(0), 1);
    CHECK_EQ_U64(test, evsaved_kit_group_in(1), 5);
    CHECK_EQ_U64(test, saved_beside_a_broken_part(THIRD_KEY), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_kit_group_in(0), 9);
    CHECK_EQ_U64(test, evsaved_kit_group_in(1), 1);
}

static void t_a_file_of_group_nothing_is_a_whole_one(ctest_t *test) {
    evsaved saved;
    evsaved_head found;
    CHECK(test, evsaved_kit_start());
    CHECK_EQ_U64(test, evsaved_kit_look(&saved, KEY, &found), EVSAVED_NONE);
    CHECK_EQ_U64(test, evsaved_kit_save(&saved, 0, KEY), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_kit_look(&saved, OTHER_KEY, &found), EVSAVED_NONE);
    CHECK_EQ_U64(test, evsaved_kit_save(&saved, 1, OTHER_KEY), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_kit_group_in(1), 1);
    CHECK_EQ_U64(test, evsaved_kit_look(&saved, KEY, &found), EVSAVED_OK);
}

static void t_begin_and_end_in_the_wrong_order(ctest_t *test) {
    const evsaved_input *three = evsaved_kit_three();
    evsaved_head head = evsaved_kit_head(1, EVSAVED_KIT_THREE, KEY);
    evsaved_head found;
    evsaved saved;
    uint32_t count = 1;
    CHECK(test, evsaved_kit_start() && evsaved_kit_reader(&saved, EVSAVED_KIT_WINDOW));
    CHECK_EQ_U64(test, evsaved_begin(&saved, &head), EVSAVED_ARG);
    CHECK_EQ_U64(test, evsaved_read_part(&saved, three[0].name, (evsaved_room){NULL, 0}, &count), EVSAVED_ARG);
    CHECK_EQ_U64(test, evsaved_find(&saved, head.key, &found), EVSAVED_NONE);
    CHECK_EQ_U64(test, evsaved_part(&saved, &three[0]), EVSAVED_ARG);
    CHECK_EQ_U64(test, evsaved_end(&saved), EVSAVED_ARG);
    head.parts = EVSAVED_PARTS_MOST + 1;
    CHECK_EQ_U64(test, evsaved_begin(&saved, &head), EVSAVED_ARG);
    head.parts = EVSAVED_KIT_THREE;
    CHECK_EQ_U64(test, evsaved_begin(&saved, &head), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_read_part(&saved, three[0].name, (evsaved_room){NULL, 0}, &count), EVSAVED_ARG);
    CHECK_EQ_U64(test, count, 0);
    CHECK_EQ_U64(test, evsaved_kit_put(&saved, &three[0]), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_kit_put(&saved, &three[1]), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_end(&saved), EVSAVED_ARG);
    CHECK_EQ_U64(test, evsaved_kit_put(&saved, &three[2]), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_kit_put(&saved, &three[0]), EVSAVED_ARG);
    CHECK_EQ_U64(test, evsaved_kit_finish(&saved), EVSAVED_OK);
    CHECK_EQ_U64(test, group_found(KEY), 1);
}

static void t_a_part_that_changes_while_it_is_written(ctest_t *test) {
    evsaved_input part = evsaved_kit_three()[1];
    evsaved saved;
    evsaved_head head = evsaved_kit_head(2, 1, KEY);
    CHECK(test, saved_once(&saved));
    CHECK_EQ_U64(test, evsaved_begin(&saved, &head), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_part(&saved, &part), EVSAVED_MORE);
    CHECK_EQ_U64(test, evsaved_end(&saved), EVSAVED_ARG);
    part.count--;
    CHECK_EQ_U64(test, evsaved_part(&saved, &part), EVSAVED_ARG);
    part.count++;
    CHECK_EQ_U64(test, evsaved_kit_put(&saved, &part), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_kit_save(&saved, 3, KEY), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_kit_group_in(1), 3);
    CHECK_EQ_U64(test, group_found(KEY), 3);
}

static void t_parts_that_cannot_be_saved(ctest_t *test) {
    static const char LONG_NAME[] = "123456789012345678901234567890123456789012345678";
    static const unsigned char ONE[] = {1};
    static const evsaved_input WRONG[] = {
        {{LONG_NAME, 48}, ONE, 1}, {{LONG_NAME, 0}, ONE, 1},           {{NULL, 1}, ONE, 1},
        {{"a\0b", 3}, ONE, 1},     {{"a", 1}, ONE, EVSAVED_PART_MOST + 1}, {{"a", 1}, NULL, 1},
    };
    static const evsaved_input RIGHT = {{LONG_NAME, 47}, ONE, 1};
    evsaved_head head = evsaved_kit_head(2, 1, KEY);
    evsaved saved;
    CHECK(test, saved_once(&saved));
    CHECK_EQ_U64(test, evsaved_begin(&saved, &head), EVSAVED_OK);
    for (uint32_t index = 0; index < 6u; index++) CHECK_EQ_U64(test, evsaved_part(&saved, &WRONG[index]), EVSAVED_ARG);
    CHECK_EQ_U64(test, evsaved_part(&saved, &RIGHT), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_kit_finish(&saved), EVSAVED_OK);
    CHECK(test, evsaved_kit_holds(&saved, &RIGHT));
}

static void t_windows_that_are_refused(ctest_t *test) {
    static const uint32_t WRONG[] = {0, 120, 132, EVSAVED_WINDOW_MOST + 8};
    evsaved_head found;
    evsaved_head head = evsaved_kit_head(1, 0, KEY);
    evsaved saved;
    CHECK(test, evsaved_kit_start());
    for (uint32_t index = 0; index < 4u; index++) CHECK(test, !evsaved_kit_reader(&saved, WRONG[index]));
    CHECK(test, !evsaved_init(&saved, simfs_port(evsaved_kit_disk()), NULL, EVSAVED_KIT_WINDOW));
    CHECK_EQ_U64(test, evsaved_find(&saved, head.key, &found), EVSAVED_ARG);
    CHECK_EQ_U64(test, evsaved_begin(&saved, &head), EVSAVED_ARG);
}

CTEST_SUITE("evsaved_turn",
            {"two_files_take_turns", t_two_files_take_turns},
            {"a_new_reader_writes_beside_the_good_one", t_a_new_reader_writes_beside_the_good_one},
            {"a_death_at_every_file_step_leaves_the_older_one_usable", t_a_death_at_every_file_step_leaves_the_older_one_usable},
            {"a_torn_write_leaves_the_older_one_usable", t_a_torn_write_leaves_the_older_one_usable},
            {"a_full_disk_leaves_the_older_one_usable", t_a_full_disk_leaves_the_older_one_usable},
            {"the_file_of_another_program", t_the_file_of_another_program},
            {"a_broken_part_counts_only_for_its_own_key", t_a_broken_part_counts_only_for_its_own_key},
            {"a_file_of_group_nothing_is_a_whole_one", t_a_file_of_group_nothing_is_a_whole_one},
            {"begin_and_end_in_the_wrong_order", t_begin_and_end_in_the_wrong_order},
            {"a_part_that_changes_while_it_is_written", t_a_part_that_changes_while_it_is_written},
            {"parts_that_cannot_be_saved", t_parts_that_cannot_be_saved},
            {"windows_that_are_refused", t_windows_that_are_refused})
