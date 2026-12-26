#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/outstore/tests/outstore_kit.h"

enum {
    LETTER_LEN = 40,
    EXTRA_A_ROWS = 2000,
    EXTRA_C_ROWS = 260141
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

CTEST_SUITE("outstore_full",
            {"a_full_index_gets_room", t_a_full_index_gets_room},
            {"a_full_disk_of_the_index_stops_no_move", t_a_full_disk_of_the_index_stops_no_move},
            {"rows_that_cannot_go_wait", t_rows_that_cannot_go_wait})
