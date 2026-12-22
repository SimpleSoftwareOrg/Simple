#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

static const uint8_t pub_derive_test_post_id[16] = {
    0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u,
    0x08u, 0x09u, 0x0Au, 0x0Bu, 0x0Cu, 0x0Du, 0x0Eu, 0x0Fu
};

static void t_pub_derive_publications_all_zero_boundary(ctest_t *test) {
    const uint8_t zeros[4] = {0u, 0u, 0u, 0u};
    const uint8_t one[4] = {0u, 0u, 1u, 0u};
    CHECK_EQ_U64(test, publications_all_zero(zeros, 0u), 1);
    CHECK_EQ_U64(test, publications_all_zero(zeros, 4u), 1);
    CHECK_EQ_U64(test, publications_all_zero(one, 4u), 0);
    CHECK_EQ_U64(test, publications_all_zero(one, 2u), 1);
}

static void t_pub_derive_publications_key_hashes_manual_sha256_input(ctest_t *test) {
    uint8_t input[21];
    uint8_t digest[SHA256_BYTES];
    uint8_t out_key[16];
    memcpy(input, pub_derive_test_post_id, 16u);
    input[16] = 0x44u;
    input[17] = 0x33u;
    input[18] = 0x22u;
    input[19] = 0x11u;
    input[20] = 0x05u;
    CHECK_EQ_U64(test, sha256_of(input, 21u, digest), 1);
    CHECK_EQ_U64(test, publications_key(pub_derive_test_post_id, 0x11223344u, 5u, out_key), 1);
    CHECK_EQ_MEM(test, out_key, 16u, digest, 16u);
}

static void t_pub_derive_publications_key_rejects_bad_arguments(ctest_t *test) {
    uint8_t out_key[16];
    memset(out_key, 0xAA, sizeof out_key);
    CHECK_EQ_U64(test, publications_key(NULL, 1u, 1u, out_key), 0);
    CHECK_EQ_U64(test, publications_key(pub_derive_test_post_id, 1u, 1u, NULL), 0);
    CHECK_EQ_U64(test, publications_key(pub_derive_test_post_id, 1u, 0u, out_key), 0);
    CHECK_EQ_U64(test, publications_key(pub_derive_test_post_id, 1u, 17u, out_key), 0);
    CHECK_EQ_U64(test, publications_key(pub_derive_test_post_id, 1u, 255u, out_key), 0);
    CHECK_EQ_U64(test, out_key[0], 0xAAu);
    CHECK_EQ_U64(test, publications_key(pub_derive_test_post_id, 1u, 1u, out_key), 1);
    CHECK_EQ_U64(test, publications_key(pub_derive_test_post_id, 1u, 16u, out_key), 1);
}

static void t_pub_derive_posting_pub_key_matches_edges(ctest_t *test) {
    uint8_t key[16];
    uint8_t changed[16];
    CHECK_EQ_U64(test, publications_key(pub_derive_test_post_id, 7u, 3u, key), 1);
    CHECK_EQ_U64(test, posting_pub_key_matches(key, pub_derive_test_post_id, 7u, 3u), 1);
    CHECK_EQ_U64(test, posting_pub_key_matches(key, pub_derive_test_post_id, 8u, 3u), 0);
    CHECK_EQ_U64(test, posting_pub_key_matches(key, pub_derive_test_post_id, 7u, 4u), 0);
    CHECK_EQ_U64(test, posting_pub_key_matches(key, pub_derive_test_post_id, 7u, 0u), 0);
    CHECK_EQ_U64(test, posting_pub_key_matches(key, pub_derive_test_post_id, 7u, 17u), 0);
    memcpy(changed, key, 16u);
    changed[0] ^= 0xFFu;
    CHECK_EQ_U64(test, posting_pub_key_matches(changed, pub_derive_test_post_id, 7u, 3u), 0);
    CHECK_EQ_U64(test, posting_pub_key_matches(NULL, pub_derive_test_post_id, 7u, 3u), 0);
    CHECK_EQ_U64(test, posting_pub_key_matches(key, NULL, 7u, 3u), 0);
}

static void t_pub_derive_publications_hash_slot_pinned_values(ctest_t *test) {
    const uint8_t zero_id[16] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    CHECK_EQ_U64(test, publications_hash_slot(zero_id, 8191u), 6405);
    CHECK_EQ_U64(test, publications_hash_slot(zero_id, 0xFFFFFFFFu), 1768495365u);
    CHECK_EQ_U64(test, publications_hash_slot(zero_id, 255u), 5);
    CHECK_EQ_U64(test, publications_hash_slot(zero_id, 0u), 0);
    CHECK_EQ_U64(test, publications_hash_slot(pub_derive_test_post_id, 8191u), 4629);
    CHECK_EQ_U64(test, publications_hash_slot(pub_derive_test_post_id, 0xFFFFFFFFu), 3372216853u);
    CHECK_EQ_U64(test, publications_hash_slot(pub_derive_test_post_id, 255u), 21);
    CHECK_EQ_U64(test, publications_hash_slot(pub_derive_test_post_id, 0u), 0);
}

CTEST_SUITE("posting_pub_derive_key",
            {"publications_all_zero_boundary", t_pub_derive_publications_all_zero_boundary},
            {"publications_key_hashes_manual_sha256_input",
             t_pub_derive_publications_key_hashes_manual_sha256_input},
            {"publications_key_rejects_bad_arguments", t_pub_derive_publications_key_rejects_bad_arguments},
            {"posting_pub_key_matches_edges", t_pub_derive_posting_pub_key_matches_edges},
            {"publications_hash_slot_pinned_values", t_pub_derive_publications_hash_slot_pinned_values})
