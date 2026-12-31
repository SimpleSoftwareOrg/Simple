#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/outstore/tests/outstore_kit.h"

enum {
    LETTER_LEN = 40,
    MANY_FILES = 1100
};

static const uint64_t start_s = (uint64_t)OUTSTORE_KIT_HOUR * OUTSTORE_HOUR_S;

static outstore_rc run_settle(size_t program, uint64_t now_s, outstore_report *report) {
    const outstore_round round = {.now_s = now_s, .ended = NULL, .ended_count = 0u};
    return outstore_settle(outstore_kit_store(program), &round, report);
}

static void t_below_the_limit_nothing_happens(ctest_t *test) {
    outstore_report report;
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    CHECK(test, outstore_kit_init_store(0, 120u, 0u));
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("abc", ""));
    CHECK_EQ_U64(test, report.moved + report.dropped, 0u);
    CHECK(test, outstore_kit_lock_free(1));
}

static void reset_abc_with(uint64_t memory_limit, uint64_t disk_limit) {
    outstore_kit_reset();
    (void)outstore_kit_seed_abc();
    (void)outstore_kit_init_store(0, memory_limit, disk_limit);
}

static bool event_is(uint32_t spot, outbook_place place, char letter, bool on_disk) {
    const outstore_kit_event event = outstore_kit_event_at(spot);
    const outindex_digest wanted = outstore_kit_letter(letter);
    return event.kind == OUTSTORE_KIT_EV_REMOVE && event.place == place && event.on_disk == on_disk &&
           outstore_kit_digest_eq(&event.digest, &wanted);
}

static void t_above_the_limit_the_oldest_goes_to_disk(ctest_t *test) {
    outstore_report report;
    reset_abc_with(100u, 100u);
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("bc", "a") && outstore_kit_rows_eq(1, "abc"));
    CHECK_EQ_U64(test, report.moved, 1u);
    reset_abc_with(50u, 100u);
    outstore_kit_clear_events();
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("c", "ab") && report.moved == 2u);
    CHECK_EQ_U64(test, outstore_kit_event_count(), 2u);
    CHECK(test, event_is(0u, OUTBOOK_MEMORY, 'a', true));
    CHECK(test, event_is(1u, OUTBOOK_MEMORY, 'b', true));
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_a_small_disk(ctest_t *test) {
    outstore_report report;
    reset_abc_with(80u, 30u);
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("bc", "") && outstore_kit_rows_eq(1, "bc"));
    CHECK_EQ_U64(test, report.dropped, 1u);
    reset_abc_with(40u, 40u);
    outstore_kit_clear_events();
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("c", "b") && report.moved == 2u && report.dropped == 1u);
    CHECK_EQ_U64(test, outstore_kit_event_count(), 3u);
    CHECK(test, event_is(0u, OUTBOOK_MEMORY, 'a', true));
    CHECK(test, event_is(1u, OUTBOOK_DISK, 'a', false));
    CHECK(test, event_is(2u, OUTBOOK_MEMORY, 'b', true));
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_a_day_without_use(ctest_t *test) {
    outstore_report report;
    const uint64_t a_time = (uint64_t)(OUTSTORE_KIT_HOUR - 10u) * OUTSTORE_HOUR_S;
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    CHECK_EQ_I64(test, run_settle(0, a_time + 86399u, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("abc", ""));
    CHECK_EQ_I64(test, run_settle(0, a_time + 86400u, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("bc", ""));
    CHECK_EQ_I64(test, run_settle(0, start_s + 80u * OUTSTORE_HOUR_S, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("", "") && outstore_kit_row_count(1) == 0u);
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_two_owners_are_nobody(ctest_t *test) {
    char bytes[LETTER_LEN];
    outindex_digest digest;
    outindex_result found;
    outstore_report report;
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    memset(bytes, 'a', sizeof bytes);
    const outstore_owner other = {.workspace = 8u, .edit = 2u, .hour = OUTSTORE_KIT_HOUR - 9u, .pinned = false};
    CHECK_EQ_I64(test, outstore_put(outstore_kit_store(1), (core_str_t){bytes, sizeof bytes}, &other, &digest), OUTSTORE_OK);
    CHECK_EQ_I64(test, outstore_note(outstore_kit_store(1), NULL, 0u), OUTSTORE_OK);
    CHECK(test, outstore_kit_row_found(0, &digest, &found) && found.workspace == 0u);
    CHECK_EQ_I64(test, run_settle(0, start_s + 80u * OUTSTORE_HOUR_S, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("a", ""));
    memset(bytes, 'd', sizeof bytes);
    const outstore_owner seven = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    const outstore_owner eight = {.workspace = 8u, .edit = 2u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    CHECK_EQ_I64(test, outstore_put(outstore_kit_store(0), (core_str_t){bytes, sizeof bytes}, &seven, &digest), OUTSTORE_OK);
    CHECK_EQ_I64(test, outstore_put(outstore_kit_store(0), (core_str_t){bytes, sizeof bytes}, &eight, &digest), OUTSTORE_OK);
    CHECK_EQ_I64(test, outstore_note(outstore_kit_store(0), NULL, 0u), OUTSTORE_OK);
    CHECK(test, outstore_kit_row_found(1, &digest, &found) && found.workspace == 0u);
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_an_ended_workspace_keeps_its_last_state(ctest_t *test) {
    outstore_report report;
    const outindex_digest c_digest = outstore_kit_letter('c');
    outbook_digest keep;
    memcpy(keep.bytes, c_digest.bytes, sizeof keep.bytes);
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    const outstore_ended ended_seven = {.workspace = 7u, .keep = &keep, .keep_count = 1u};
    const outstore_round round_seven = {.now_s = start_s, .ended = &ended_seven, .ended_count = 1u};
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round_seven, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("c", "") && report.dropped == 2u);
    CHECK_EQ_U64(test, outstore_kit_store(0)->going_count, 2u);
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    const outstore_ended ended_eight = {.workspace = 8u, .keep = NULL, .keep_count = 0u};
    const outstore_round round_eight = {.now_s = start_s, .ended = &ended_eight, .ended_count = 1u};
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round_eight, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("abc", "") && report.dropped == 0u);
    CHECK_EQ_U64(test, outstore_kit_store(0)->going_count, 0u);
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_what_a_build_reads_is_not_dropped(ctest_t *test) {
    outstore_report report;
    int32_t descriptor = -1;
    const outindex_digest a_digest = outstore_kit_letter('a');
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    CHECK(test, outstore_kit_init_store(0, 50u, 30u));
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("c", ""));
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    CHECK(test, outstore_kit_init_store(0, 50u, 30u));
    CHECK_EQ_I64(test, outstore_pin(outstore_kit_store(1), &a_digest, 1u), OUTSTORE_OK);
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("a", ""));
    CHECK_EQ_I64(test, outstore_open(outstore_kit_store(1), &a_digest, &descriptor), OUTSTORE_OK);
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_pins_that_cannot_be_read_stop_all(ctest_t *test) {
    uint8_t bytes[128];
    outstore_report report;
    const outindex_digest a_digest = outstore_kit_letter('a');
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    CHECK(test, outstore_kit_init_store(0, 50u, 30u));
    CHECK_EQ_I64(test, outstore_pin(outstore_kit_store(1), &a_digest, 1u), OUTSTORE_OK);
    const size_t len = outstore_kit_read_name(OUTSTORE_KIT_INDEX, "pins-00", bytes, sizeof bytes);
    CHECK(test, len > 0u);
    bytes[0] ^= 0xffu;
    CHECK(test, outstore_kit_write_name(OUTSTORE_KIT_INDEX, "pins-00", (core_str_t){(const char *)bytes, len}));
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_DAMAGED);
    CHECK(test, outstore_kit_state_eq("abc", "") && outstore_kit_rows_eq(1, "abc"));
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_a_file_without_a_row(ctest_t *test) {
    char d_bytes[LETTER_LEN];
    outstore_report report;
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    memset(d_bytes, 'd', sizeof d_bytes);
    const outindex_digest d_digest = outstore_kit_letter('d');
    CHECK(test, outstore_kit_write_raw(OUTBOOK_MEMORY, &d_digest, (core_str_t){d_bytes, sizeof d_bytes}));
    CHECK(test, outstore_kit_init_store(0, 100u, 100u));
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("cd", "ab") && outstore_kit_rows_eq(1, "abc"));
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_a_row_without_a_file(ctest_t *test) {
    outstore_report report;
    const outindex_digest b_digest = outstore_kit_letter('b');
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    CHECK(test, outstore_kit_remove_raw(OUTBOOK_MEMORY, &b_digest));
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_rows_eq(1, "ac"));
    CHECK(test, outstore_kit_lock_free(1));
}

static void put_d_and_note(void *context) {
    char d_bytes[LETTER_LEN];
    outindex_digest digest;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    (void)context;
    memset(d_bytes, 'd', sizeof d_bytes);
    (void)outstore_put(outstore_kit_store(1), (core_str_t){d_bytes, sizeof d_bytes}, &owner, &digest);
    (void)outstore_note(outstore_kit_store(1), NULL, 0u);
}

static void remove_a_raw(void *context) {
    const outindex_digest a_digest = outstore_kit_letter('a');
    (void)context;
    (void)outstore_kit_remove_raw(OUTBOOK_MEMORY, &a_digest);
}

static const outstore_kit_hook_ops put_d_and_note_ops = {put_d_and_note};
static const outstore_kit_hook_ops remove_a_raw_ops = {remove_a_raw};

static void t_what_came_after_the_list(ctest_t *test) {
    outstore_report report;
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    outstore_kit_hook_lock(0, 1u, &put_d_and_note_ops, NULL);
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_hooked());
    CHECK(test, outstore_kit_state_eq("abcd", "") && outstore_kit_rows_eq(1, "abcd"));
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    outstore_kit_hook_lock(0, 1u, &remove_a_raw_ops, NULL);
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_hooked());
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_rows_eq(1, "bc"));
    CHECK(test, outstore_kit_lock_free(1));
}

static bool write_a_disk(void) {
    char a_bytes[LETTER_LEN];
    const outindex_digest a_digest = outstore_kit_letter('a');
    memset(a_bytes, 'a', sizeof a_bytes);
    return outstore_kit_write_raw(OUTBOOK_DISK, &a_digest, (core_str_t){a_bytes, sizeof a_bytes});
}

static void t_in_both_folders(ctest_t *test) {
    char bad[1] = {'y'};
    int32_t descriptor = -1;
    outstore_report report;
    const outindex_digest a_digest = outstore_kit_letter('a');
    reset_abc_with(100u, 100u);
    CHECK(test, write_a_disk());
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("bc", "a") && report.moved == 1u);
    reset_abc_with(1000u, 1000u);
    CHECK(test, write_a_disk() && outstore_kit_write_raw(OUTBOOK_MEMORY, &a_digest, (core_str_t){bad, sizeof bad}));
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("bc", "a"));
    CHECK_EQ_I64(test, outstore_open(outstore_kit_store(1), &a_digest, &descriptor), OUTSTORE_OK);
    CHECK_EQ_I64(test, descriptor, 101);
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_damaged_before_its_move(ctest_t *test) {
    char bad[LETTER_LEN];
    outstore_report report;
    const outindex_digest a_digest = outstore_kit_letter('a');
    memset(bad, 'x', sizeof bad);
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    CHECK(test, outstore_kit_write_raw(OUTBOOK_MEMORY, &a_digest, (core_str_t){bad, sizeof bad}));
    CHECK(test, outstore_kit_init_store(0, 50u, 100u));
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_state_eq("c", "b") && outstore_kit_rows_eq(1, "bc"));
    CHECK(test, report.lost == 1u && report.moved == 1u);
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_the_disk_is_full(ctest_t *test) {
    outstore_report report;
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    CHECK(test, outstore_kit_fault(OUTBOOK_DISK, SIMFS_FAULT_NO_SPACE, 30u));
    CHECK(test, outstore_kit_init_store(0, 50u, 100u));
    CHECK_EQ_I64(test, run_settle(0, start_s, &report), OUTSTORE_OK);
    CHECK(test, report.disk_full && outstore_kit_state_eq("abc", "") && outstore_kit_rows_eq(1, "abc"));
    CHECK(test, outstore_kit_lock_free(1));
}

static bool hold_check_ok;

static void check_hold(void *context) {
    (void)context;
    hold_check_ok = outstore_kit_lock_free(0);
}

static const outstore_kit_hook_ops check_hold_ops = {check_hold};

static bool put_many(size_t program) {
    char word[16];
    outindex_digest digest;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    for (uint32_t number = 1u; number <= MANY_FILES; number++) {
        const int32_t len = snprintf(word, sizeof word, "%u", number);
        if (outstore_put(outstore_kit_store(program), (core_str_t){word, (size_t)len}, &owner, &digest) != OUTSTORE_OK) return false;
    }
    return outstore_note(outstore_kit_store(program), NULL, 0u) == OUTSTORE_OK;
}

static void t_a_turn_gives_the_lock_back(ctest_t *test) {
    outstore_report report;
    outstore_kit_reset();
    CHECK(test, outstore_kit_init_store(0, 100000u, 100000u) && put_many(0));
    CHECK(test, outstore_kit_init_store(1, 0u, 100000u));
    hold_check_ok = false;
    outstore_kit_hook_lock(1, 2u, &check_hold_ops, NULL);
    CHECK_EQ_I64(test, run_settle(1, start_s, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_hooked() && hold_check_ok);
    CHECK(test, report.turns == 2u && report.moved == MANY_FILES);
    CHECK(test, outstore_kit_lock_free(0));
}

CTEST_SUITE("outstore_settle",
            {"below_the_limit_nothing_happens", t_below_the_limit_nothing_happens},
            {"above_the_limit_the_oldest_goes_to_disk", t_above_the_limit_the_oldest_goes_to_disk},
            {"a_small_disk", t_a_small_disk},
            {"a_day_without_use", t_a_day_without_use},
            {"two_owners_are_nobody", t_two_owners_are_nobody},
            {"an_ended_workspace_keeps_its_last_state", t_an_ended_workspace_keeps_its_last_state},
            {"what_a_build_reads_is_not_dropped", t_what_a_build_reads_is_not_dropped},
            {"pins_that_cannot_be_read_stop_all", t_pins_that_cannot_be_read_stop_all},
            {"a_file_without_a_row", t_a_file_without_a_row},
            {"a_row_without_a_file", t_a_row_without_a_file},
            {"what_came_after_the_list", t_what_came_after_the_list},
            {"in_both_folders", t_in_both_folders},
            {"damaged_before_its_move", t_damaged_before_its_move},
            {"the_disk_is_full", t_the_disk_is_full},
            {"a_turn_gives_the_lock_back", t_a_turn_gives_the_lock_back})
