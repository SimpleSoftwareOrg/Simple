#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/outstore/tests/outstore_kit.h"

enum {
    LETTER_LEN = 40,
    EXTRA_A_ROWS = 2000,
    EXTRA_C_ROWS = 260141,
    THREE_TURN_FILES = OUTSTORE_TURN_ORDERS * 2 + 1
};

static const uint64_t start_s = (uint64_t)OUTSTORE_KIT_HOUR * OUTSTORE_HOUR_S;
static outindex_result batch[OUTINDEX_WINDOW];

static outindex_digest keyed_digest(uint64_t number) {
    outindex_digest digest = {{0}};
    memcpy(digest.bytes, &number, sizeof number);
    return digest;
}

static bool add_many(uint32_t first, uint32_t count, const outindex_digest *digest, uint32_t hour) {
    uint32_t done = 0u;
    while (done < count) {
        const uint32_t chunk = count - done > OUTINDEX_WINDOW ? OUTINDEX_WINDOW : count - done;
        for (uint32_t spot = 0; spot < chunk; spot++) {
            batch[spot] = (outindex_result){
                .key = keyed_digest((uint64_t)first + done + spot + 1u),
                .digest = *digest,
                .workspace = 7u,
                .edit = 1u,
                .hour = hour,
            };
        }
        if (outindex_add(outstore_kit_index(0), batch, chunk) != OUTINDEX_OK) return false;
        done += chunk;
    }
    return true;
}

static void fill_full_index(ctest_t *test) {
    const outindex_digest a_digest = outstore_kit_letter('a');
    const outindex_digest c_digest = outstore_kit_letter('c');
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    CHECK(test, add_many(0u, EXTRA_A_ROWS, &a_digest, OUTSTORE_KIT_HOUR - 10u));
    CHECK(test, add_many(EXTRA_A_ROWS, EXTRA_C_ROWS, &c_digest, OUTSTORE_KIT_HOUR - 8u));
    CHECK_EQ_U64(test, outstore_kit_row_count(1), OUTINDEX_KEYS);
}

static void t_a_full_index_gets_room(ctest_t *test) {
    char d_bytes[LETTER_LEN];
    outindex_digest d_digest;
    outindex_result found;
    outstore_report report;
    const outindex_digest pinned[] = {outstore_kit_letter('a'), outstore_kit_letter('b'), outstore_kit_letter('c')};
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    memset(d_bytes, 'd', sizeof d_bytes);
    fill_full_index(test);
    CHECK_EQ_I64(test, outstore_put(outstore_kit_store(0), (core_str_t){d_bytes, sizeof d_bytes}, &owner, &d_digest), OUTSTORE_OK);
    CHECK_EQ_I64(test, outstore_pin(outstore_kit_store(1), pinned, 3u), OUTSTORE_OK);
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_FULL);
    CHECK(test, report.turns == 2u && outstore_kit_state_eq("abcd", ""));
    CHECK_EQ_U64(test, outstore_kit_row_count(1), OUTINDEX_KEYS);
    CHECK_EQ_I64(test, outstore_unpin(outstore_kit_store(1), pinned, 3u), OUTSTORE_OK);
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_OK);
    CHECK(test, report.turns == 2u && report.dropped == 1u && outstore_kit_state_eq("bcd", ""));
    CHECK_EQ_U64(test, outstore_kit_row_count(1), 260144u);
    CHECK(test, outstore_kit_row_found(1, &d_digest, &found));
    CHECK(test, outstore_kit_lock_free(1));
}

static outstore_rc put_d(size_t program, outindex_digest *digest) {
    char d_bytes[LETTER_LEN];
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    memset(d_bytes, 'd', sizeof d_bytes);
    return outstore_put(outstore_kit_store(program), (core_str_t){d_bytes, sizeof d_bytes}, &owner, digest);
}

static void check_index_full_settle(ctest_t *test, const outstore_round *round) {
    outstore_report report;
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), round, &report), OUTSTORE_NO_ROOM);
    CHECK(test, outstore_kit_state_eq("cd", "ab") && report.moved == 2u);
    CHECK(test, outstore_kit_rows_eq(1, "abc"));
    CHECK(test, outstore_kit_fault(OUTSTORE_KIT_INDEX, SIMFS_FAULT_NONE, 0u));
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), round, &report), OUTSTORE_OK);
    CHECK(test, report.moved == 0u && report.dropped == 0u && outstore_kit_rows_eq(1, "abcd"));
}

static void t_a_full_disk_of_the_index_stops_no_move(ctest_t *test) {
    outindex_digest d_digest;
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc() && outstore_kit_init_store(0, 100u, 100u));
    CHECK_EQ_I64(test, put_d(0, &d_digest), OUTSTORE_OK);
    CHECK(test, outstore_kit_fault(OUTSTORE_KIT_INDEX, SIMFS_FAULT_NO_SPACE, 0u));
    check_index_full_settle(test, &round);
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_rows_that_cannot_go_wait(ctest_t *test) {
    outstore_report report;
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    CHECK(test, outstore_kit_init_store(0, 80u, 30u));
    CHECK(test, outstore_kit_fault(OUTSTORE_KIT_INDEX, SIMFS_FAULT_NO_SPACE, 0u));
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_OK);
    CHECK(test, report.disk_full && outstore_kit_state_eq("bc", "") && outstore_kit_rows_eq(1, "abc"));
    CHECK(test, outstore_kit_fault(OUTSTORE_KIT_INDEX, SIMFS_FAULT_NONE, 0u));
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_OK);
    CHECK(test, outstore_kit_rows_eq(1, "bc"));
    CHECK(test, outstore_kit_lock_free(1));
}

typedef struct next_hook {
    const outstore_kit_hook_ops *hook_ops;
} next_hook;

static void clear_index_fault(void *context) {
    (void)context;
    (void)outstore_kit_fault(OUTSTORE_KIT_INDEX, SIMFS_FAULT_NONE, 0u);
}

static void fail_index_fsync(void *context) {
    (void)context;
    (void)outstore_kit_fault(OUTSTORE_KIT_INDEX, SIMFS_FAULT_NONE, 0u);
    (void)outstore_kit_fault(OUTSTORE_KIT_INDEX, SIMFS_FAULT_FSYNC_IO, 1u);
}

static void hold_other_lock(void *context) {
    (void)context;
    (void)outstore_kit_fault(OUTSTORE_KIT_INDEX, SIMFS_FAULT_NONE, 0u);
    (void)outindex_hold(outstore_kit_index(1));
}

static void block_index_rewrite(void *context) {
    (void)context;
    (void)outstore_kit_write_name(OUTSTORE_KIT_INDEX, "index", (core_str_t){"", 0u});
    (void)outstore_kit_fault(OUTSTORE_KIT_INDEX, SIMFS_FAULT_NO_SPACE, 0u);
}

static const outstore_kit_hook_ops clear_index_fault_ops = {clear_index_fault};
static const outstore_kit_hook_ops fail_index_fsync_ops = {fail_index_fsync};
static const outstore_kit_hook_ops hold_other_lock_ops = {hold_other_lock};
static const outstore_kit_hook_ops block_index_rewrite_ops = {block_index_rewrite};

static void block_then_hook_note(void *context) {
    const next_hook *next = context;
    block_index_rewrite(NULL);
    outstore_kit_hook_lock(0, 2u, next->hook_ops, NULL);
}

static void block_first_note_then_busy(void *context) {
    (void)context;
    (void)outstore_kit_fault(OUTSTORE_KIT_INDEX, SIMFS_FAULT_NO_SPACE, 0u);
    outstore_kit_hook_lock(0, 2u, &hold_other_lock_ops, NULL);
}

static const outstore_kit_hook_ops block_then_hook_note_ops = {block_then_hook_note};
static const outstore_kit_hook_ops block_first_note_then_busy_ops = {block_first_note_then_busy};

static bool put_many_files(size_t program, uint32_t count) {
    char word[16];
    outindex_digest digest;
    const outstore_owner owner = {.workspace = 7u, .edit = 1u, .hour = OUTSTORE_KIT_HOUR, .pinned = false};
    for (uint32_t number = 1u; number <= count; number++) {
        const int32_t len = snprintf(word, sizeof word, "%u", number);
        if (outstore_put(outstore_kit_store(program), (core_str_t){word, (size_t)len}, &owner, &digest) != OUTSTORE_OK) return false;
    }
    return outstore_note(outstore_kit_store(program), NULL, 0u) == OUTSTORE_OK;
}

static void check_first_settle_no_room(ctest_t *test, const outstore_round *round) {
    outstore_report report;
    outstore_kit_hook_lock(0, 1u, &block_index_rewrite_ops, NULL);
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), round, &report), OUTSTORE_NO_ROOM);
    CHECK(test, outstore_kit_hooked());
    CHECK_EQ_U64(test, report.turns, 0u);
    CHECK_EQ_U64(test, report.moved, 0u);
    CHECK(test, outstore_kit_state_eq("abc", ""));
}

static void check_abc_split(ctest_t *test, uint32_t want_memory, uint32_t want_disk) {
    const char letters[] = "abc";
    uint32_t in_memory = 0u;
    uint32_t on_disk = 0u;
    for (size_t spot = 0; spot < 3u; spot++) {
        const outindex_digest digest = outstore_kit_letter(letters[spot]);
        if (outstore_kit_has(OUTBOOK_MEMORY, &digest)) in_memory++;
        if (outstore_kit_has(OUTBOOK_DISK, &digest)) on_disk++;
    }
    CHECK_EQ_U64(test, in_memory, want_memory);
    CHECK_EQ_U64(test, on_disk, want_disk);
}

static void t_a_settle_that_found_no_room_says_so(ctest_t *test) {
    outstore_report report;
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc());
    CHECK(test, outstore_kit_init_store(0, 50u, 100u));
    check_first_settle_no_room(test, &round);
    CHECK(test, outstore_kit_fault(OUTSTORE_KIT_INDEX, SIMFS_FAULT_NONE, 0u));
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_OK);
    CHECK_EQ_U64(test, report.turns, 1u);
    CHECK_EQ_U64(test, report.moved, 2u);
    check_abc_split(test, 1u, 2u);
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_a_settle_writes_its_last_note_and_keeps_no_room(ctest_t *test) {
    outindex_digest d_digest;
    outindex_result found;
    outstore_report report;
    static next_hook clear_next;
    clear_next = (next_hook){&clear_index_fault_ops};
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc() && outstore_kit_init_store(0, 50u, 100u));
    CHECK_EQ_I64(test, put_d(0, &d_digest), OUTSTORE_OK);
    outstore_kit_hook_lock(0, 1u, &block_then_hook_note_ops, &clear_next);
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_NO_ROOM);
    CHECK(test, outstore_kit_hooked() && report.turns == 0u && report.moved == 0u);
    CHECK(test, outstore_kit_row_found(1, &d_digest, &found));
    CHECK(test, outstore_kit_lock_free(1));
}

static void check_turn_no_room(ctest_t *test, uint32_t fail_turn, uint32_t want_turns, uint32_t want_moved) {
    outstore_report report;
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    outstore_kit_reset();
    CHECK(test, outstore_kit_init_store(0, 100000u, 100000u) && put_many_files(0, THREE_TURN_FILES));
    CHECK(test, outstore_kit_init_store(1, 0u, 100000u));
    outstore_kit_hook_lock(1, fail_turn, &block_index_rewrite_ops, NULL);
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(1), &round, &report), OUTSTORE_NO_ROOM);
    CHECK(test, outstore_kit_hooked() && report.turns == want_turns && report.moved == want_moved);
    CHECK(test, outstore_kit_fault(OUTSTORE_KIT_INDEX, SIMFS_FAULT_NONE, 0u));
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(1), &round, &report), OUTSTORE_OK);
    CHECK_EQ_U64(test, report.moved, THREE_TURN_FILES - want_moved);
    CHECK_EQ_U64(test, report.turns, 3u - want_turns);
    CHECK(test, outstore_kit_lock_free(0));
}

static void t_a_middle_turn_that_found_no_room_keeps_what_moved(ctest_t *test) {
    check_turn_no_room(test, 2u, 1u, OUTSTORE_TURN_ORDERS);
}

static void t_the_last_turn_that_found_no_room_keeps_what_moved(ctest_t *test) {
    check_turn_no_room(test, 3u, 2u, OUTSTORE_TURN_ORDERS * 2u);
}

static void check_note_busy_vs_no_room(ctest_t *test) {
    outindex_digest d_digest;
    outstore_report report;
    static next_hook busy_next;
    busy_next = (next_hook){&hold_other_lock_ops};
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc() && outstore_kit_init_store(0, 50u, 100u));
    CHECK_EQ_I64(test, put_d(0, &d_digest), OUTSTORE_OK);
    outstore_kit_hook_lock(0, 1u, &block_then_hook_note_ops, &busy_next);
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_NO_ROOM);
    CHECK(test, outstore_kit_hooked() && report.turns == 0u && report.moved == 0u);
    outindex_release(outstore_kit_index(1));
    CHECK(test, outstore_kit_lock_free(1));
}

static void check_note_failed_vs_no_room(ctest_t *test) {
    outindex_digest d_digest;
    outstore_report report;
    static next_hook fail_next;
    fail_next = (next_hook){&fail_index_fsync_ops};
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc() && outstore_kit_init_store(0, 50u, 100u));
    CHECK_EQ_I64(test, put_d(0, &d_digest), OUTSTORE_OK);
    outstore_kit_hook_lock(0, 1u, &block_then_hook_note_ops, &fail_next);
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_FAILED);
    CHECK(test, outstore_kit_hooked() && report.turns == 0u && report.moved == 0u);
    CHECK(test, outstore_kit_lock_free(1));
}

static void check_note_busy_vs_ok(ctest_t *test) {
    outindex_digest d_digest;
    outstore_report report;
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc() && outstore_kit_init_store(0, 1000u, 1000u));
    CHECK_EQ_I64(test, put_d(0, &d_digest), OUTSTORE_OK);
    outstore_kit_hook_lock(0, 1u, &block_first_note_then_busy_ops, NULL);
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_BUSY);
    CHECK(test, outstore_kit_hooked() && report.turns == 1u);
    outindex_release(outstore_kit_index(1));
    CHECK(test, outstore_kit_lock_free(1));
}

static void t_a_note_and_a_turn_both_fail(ctest_t *test) {
    check_note_busy_vs_no_room(test);
    check_note_failed_vs_no_room(test);
    check_note_busy_vs_ok(test);
}

typedef struct busy_stop {
    bool turn_entered;
    bool note_entered;
} busy_stop;

static void watch_and_release_other(void *context) {
    busy_stop *stop = context;
    stop->note_entered = true;
    outindex_release(outstore_kit_index(1));
}

static const outstore_kit_hook_ops watch_and_release_other_ops = {watch_and_release_other};

static void hold_other_then_watch_note(void *context) {
    busy_stop *stop = context;
    stop->turn_entered = true;
    hold_other_lock(NULL);
    outstore_kit_hook_lock(0, 1u, &watch_and_release_other_ops, stop);
}

static const outstore_kit_hook_ops hold_other_then_watch_note_ops = {hold_other_then_watch_note};

static void block_note_then_busy_turn(void *context) {
    (void)outstore_kit_fault(OUTSTORE_KIT_INDEX, SIMFS_FAULT_NO_SPACE, 0u);
    outstore_kit_hook_lock(0, 1u, &hold_other_then_watch_note_ops, context);
}

static const outstore_kit_hook_ops block_note_then_busy_turn_ops = {block_note_then_busy_turn};

static void t_a_busy_turn_stops_without_the_last_note(ctest_t *test) {
    outindex_digest d_digest;
    outindex_result found;
    outstore_report report;
    static busy_stop stop;
    stop = (busy_stop){false, false};
    const outstore_round round = {.now_s = start_s, .ended = NULL, .ended_count = 0u};
    outstore_kit_reset();
    CHECK(test, outstore_kit_seed_abc() && outstore_kit_init_store(0, 50u, 100u));
    CHECK_EQ_I64(test, put_d(0, &d_digest), OUTSTORE_OK);
    outstore_kit_hook_lock(0, 1u, &block_note_then_busy_turn_ops, &stop);
    CHECK_EQ_I64(test, outstore_settle(outstore_kit_store(0), &round, &report), OUTSTORE_BUSY);
    CHECK(test, stop.turn_entered && !stop.note_entered);
    CHECK(test, report.turns == 0u && report.moved == 0u);
    CHECK_EQ_U64(test, outstore_kit_store(0)->waiting_count, 1u);
    if (!stop.note_entered) outindex_release(outstore_kit_index(1));
    CHECK(test, !outstore_kit_row_found(1, &d_digest, &found));
    CHECK(test, outstore_kit_lock_free(1));
}

CTEST_SUITE("outstore_full",
            {"a_full_index_gets_room", t_a_full_index_gets_room},
            {"a_full_disk_of_the_index_stops_no_move", t_a_full_disk_of_the_index_stops_no_move},
            {"rows_that_cannot_go_wait", t_rows_that_cannot_go_wait},
            {"a_settle_that_found_no_room_says_so", t_a_settle_that_found_no_room_says_so},
            {"a_settle_writes_its_last_note_and_keeps_no_room", t_a_settle_writes_its_last_note_and_keeps_no_room},
            {"a_middle_turn_that_found_no_room_keeps_what_moved", t_a_middle_turn_that_found_no_room_keeps_what_moved},
            {"the_last_turn_that_found_no_room_keeps_what_moved", t_the_last_turn_that_found_no_room_keeps_what_moved},
            {"a_note_and_a_turn_both_fail", t_a_note_and_a_turn_both_fail},
            {"a_busy_turn_stops_without_the_last_note", t_a_busy_turn_stops_without_the_last_note})
