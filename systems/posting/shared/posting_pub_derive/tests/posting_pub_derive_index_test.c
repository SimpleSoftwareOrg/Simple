#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

static uint16_t pub_derive_test_index[8192];
static publications_record pub_derive_test_records[4];

static const uint8_t pub_derive_test_id_a[16] = {
    0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u,
    0x18u, 0x19u, 0x1Au, 0x1Bu, 0x1Cu, 0x1Du, 0x1Eu, 0x1Fu
};
static const uint8_t pub_derive_test_id_b[16] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};

static void pub_derive_test_clear_index_and_records(void) {
    memset(pub_derive_test_index, 0, sizeof pub_derive_test_index);
    memset(pub_derive_test_records, 0, sizeof pub_derive_test_records);
}

static void t_pub_derive_posting_pub_safe_count_clamps(ctest_t *test) {
    CHECK_EQ_U64(test, posting_pub_safe_count(0u, 0u), 0);
    CHECK_EQ_U64(test, posting_pub_safe_count(5u, 0u), 0);
    CHECK_EQ_U64(test, posting_pub_safe_count(0u, 10u), 0);
    CHECK_EQ_U64(test, posting_pub_safe_count(5u, 10u), 5);
    CHECK_EQ_U64(test, posting_pub_safe_count(10u, 10u), 10);
    CHECK_EQ_U64(test, posting_pub_safe_count(11u, 10u), 10);
    CHECK_EQ_U64(test, posting_pub_safe_count(4096u, 4096u), 4096);
    CHECK_EQ_U64(test, posting_pub_safe_count(4097u, 4096u), 4096);
    CHECK_EQ_U64(test, posting_pub_safe_count(UINT32_MAX, 4096u), 4096);
}

static void t_pub_derive_posting_pub_slot_valid_accepts_states(ctest_t *test) {
    pub_derive_test_clear_index_and_records();
    for (uint8_t state = 1u; state <= 6u; state++) {
        pub_derive_test_records[0].state = state;
        CHECK_EQ_U64(test, posting_pub_slot_valid(pub_derive_test_records, 1u, 0u), 1);
    }
}

static void t_pub_derive_posting_pub_slot_valid_rejects_edges(ctest_t *test) {
    pub_derive_test_clear_index_and_records();
    pub_derive_test_records[0].state = 1u;
    pub_derive_test_records[1].state = 6u;
    CHECK_EQ_U64(test, posting_pub_slot_valid(NULL, 1u, 0u), 0);
    CHECK_EQ_U64(test, posting_pub_slot_valid(pub_derive_test_records, 0u, 0u), 0);
    CHECK_EQ_U64(test, posting_pub_slot_valid(pub_derive_test_records, 1u, 1u), 0);
    CHECK_EQ_U64(test, posting_pub_slot_valid(pub_derive_test_records, 2u, 1u), 1);
    CHECK_EQ_U64(test, posting_pub_slot_valid(pub_derive_test_records, 2u, 2u), 0);
    CHECK_EQ_U64(test, posting_pub_slot_valid(pub_derive_test_records, 2u, SIZE_MAX), 0);
    pub_derive_test_records[0].state = 0u;
    CHECK_EQ_U64(test, posting_pub_slot_valid(pub_derive_test_records, 2u, 0u), 0);
    pub_derive_test_records[0].state = 7u;
    CHECK_EQ_U64(test, posting_pub_slot_valid(pub_derive_test_records, 2u, 0u), 0);
    pub_derive_test_records[0].state = 255u;
    CHECK_EQ_U64(test, posting_pub_slot_valid(pub_derive_test_records, 2u, 0u), 0);
}

static void t_pub_derive_posting_pub_find_slot_null_arguments(ctest_t *test) {
    pub_derive_test_clear_index_and_records();
    CHECK_EQ_U64(test, posting_pub_find_slot(NULL, pub_derive_test_index, 1u, pub_derive_test_id_a), 65535);
    CHECK_EQ_U64(test, posting_pub_find_slot(pub_derive_test_records, NULL, 1u, pub_derive_test_id_a), 65535);
    CHECK_EQ_U64(test, posting_pub_find_slot(pub_derive_test_records, pub_derive_test_index, 1u, NULL), 65535);
}

static void t_pub_derive_posting_pub_find_slot_indexed_and_probed(ctest_t *test) {
    uint32_t start;
    pub_derive_test_clear_index_and_records();
    memcpy(pub_derive_test_records[0].pub_id, pub_derive_test_id_a, 16u);
    memcpy(pub_derive_test_records[1].pub_id, pub_derive_test_id_b, 16u);
    pub_derive_test_records[0].state = 1u;
    pub_derive_test_records[1].state = 2u;
    start = publications_hash_slot(pub_derive_test_id_a, 8191u);
    pub_derive_test_index[start] = 2u;
    pub_derive_test_index[(start + 1u) & 8191u] = 1u;
    CHECK_EQ_U64(test, posting_pub_find_slot(pub_derive_test_records, pub_derive_test_index, 2u, pub_derive_test_id_a), 0);
    CHECK_EQ_U64(test, posting_pub_find_slot(pub_derive_test_records, pub_derive_test_index, 2u, pub_derive_test_id_b), 1);
}

static void t_pub_derive_posting_pub_find_slot_falls_back_to_scan(ctest_t *test) {
    uint32_t start;
    pub_derive_test_clear_index_and_records();
    memcpy(pub_derive_test_records[0].pub_id, pub_derive_test_id_a, 16u);
    memcpy(pub_derive_test_records[1].pub_id, pub_derive_test_id_a, 16u);
    pub_derive_test_records[0].state = 0u;
    pub_derive_test_records[1].state = 3u;
    CHECK_EQ_U64(test, posting_pub_find_slot(pub_derive_test_records, pub_derive_test_index, 2u, pub_derive_test_id_a), 1);
    pub_derive_test_records[1].state = 0u;
    CHECK_EQ_U64(test, posting_pub_find_slot(pub_derive_test_records, pub_derive_test_index, 2u, pub_derive_test_id_a), 65535);
    pub_derive_test_records[0].state = 1u;
    start = publications_hash_slot(pub_derive_test_id_a, 8191u);
    pub_derive_test_index[start] = 65535u;
    CHECK_EQ_U64(test, posting_pub_find_slot(pub_derive_test_records, pub_derive_test_index, 1u, pub_derive_test_id_a), 0);
}

static void t_pub_derive_posting_pub_index_insert_writes_slot_plus_one(ctest_t *test) {
    pub_derive_test_clear_index_and_records();
    CHECK_EQ_U64(test, posting_pub_index_insert(pub_derive_test_index, pub_derive_test_id_a, 0u), 1);
    CHECK_EQ_U64(test, pub_derive_test_index[publications_hash_slot(pub_derive_test_id_a, 8191u)], 1);
    CHECK_EQ_U64(test, posting_pub_index_insert(pub_derive_test_index, pub_derive_test_id_b, 4095u), 1);
    CHECK_EQ_U64(test, pub_derive_test_index[publications_hash_slot(pub_derive_test_id_b, 8191u)], 4096);
    CHECK_EQ_U64(test, posting_pub_index_insert(pub_derive_test_index, pub_derive_test_id_b, 4096u), 0);
    CHECK_EQ_U64(test, posting_pub_index_insert(pub_derive_test_index, pub_derive_test_id_b, UINT32_MAX), 0);
    CHECK_EQ_U64(test, posting_pub_index_insert(NULL, pub_derive_test_id_b, 0u), 0);
    CHECK_EQ_U64(test, posting_pub_index_insert(pub_derive_test_index, NULL, 0u), 0);
}

static void t_pub_derive_posting_pub_index_insert_probes_and_wraps(ctest_t *test) {
    uint32_t start = publications_hash_slot(pub_derive_test_id_a, 8191u);
    pub_derive_test_clear_index_and_records();
    for (uint32_t probe = start; probe < 8192u; probe++) {
        pub_derive_test_index[probe] = 1u;
    }
    CHECK_EQ_U64(test, posting_pub_index_insert(pub_derive_test_index, pub_derive_test_id_a, 7u), 1);
    CHECK_EQ_U64(test, pub_derive_test_index[0], 8);
    memset(pub_derive_test_index, 0xFF, sizeof pub_derive_test_index);
    CHECK_EQ_U64(test, posting_pub_index_insert(pub_derive_test_index, pub_derive_test_id_b, 3u), 0);
}

CTEST_SUITE("posting_pub_derive_index",
            {"posting_pub_safe_count_clamps", t_pub_derive_posting_pub_safe_count_clamps},
            {"posting_pub_slot_valid_accepts_states", t_pub_derive_posting_pub_slot_valid_accepts_states},
            {"posting_pub_slot_valid_rejects_edges", t_pub_derive_posting_pub_slot_valid_rejects_edges},
            {"posting_pub_find_slot_null_arguments", t_pub_derive_posting_pub_find_slot_null_arguments},
            {"posting_pub_find_slot_indexed_and_probed", t_pub_derive_posting_pub_find_slot_indexed_and_probed},
            {"posting_pub_find_slot_falls_back_to_scan", t_pub_derive_posting_pub_find_slot_falls_back_to_scan},
            {"posting_pub_index_insert_writes_slot_plus_one",
             t_pub_derive_posting_pub_index_insert_writes_slot_plus_one},
            {"posting_pub_index_insert_probes_and_wraps",
             t_pub_derive_posting_pub_index_insert_probes_and_wraps})
