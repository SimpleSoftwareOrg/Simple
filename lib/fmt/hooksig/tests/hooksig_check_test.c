#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/hooksig/hooksig.h"

enum { PREFIX_BYTES = 7, HEX_BYTES = 64, HEADER_BYTES = 71 };

static const uint8_t HOOKSIG_CASE1_KEY[] = {0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b,
                                            0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b};
static const uint8_t HOOKSIG_CASE1_BODY[] = "Hi There";
static const char HOOKSIG_CASE1_TAG[] = "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7";
static const uint8_t HOOKSIG_CASE2_KEY[] = "Jefe";
static const uint8_t HOOKSIG_CASE2_BODY[] = "what do ya want for nothing?";
static const char HOOKSIG_CASE2_TAG[] = "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843";
static const char HOOKSIG_CASE2_TAG_UPPER[] = "5BDCC146BF60754E6A042426089575C75A003F089D2739839DEC58B964EC3843";
static const char HOOKSIG_CASE2_TAG_MIXED[] = "5bDcC146Bf60754e6A042426089575C75a003F089d2739839DeC58b964eC3843";
static const uint8_t HOOKSIG_CASE3_KEY[] = {0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa,
                                            0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa};
static const uint8_t HOOKSIG_CASE3_BODY[] = {
    0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd,
    0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd,
    0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd, 0xdd};
static const char HOOKSIG_CASE3_TAG[] = "773ea91e36800e46854db8ebd09181a72959098b3ef8c122d9635514ced565fe";
static const uint8_t HOOKSIG_CASE4_KEY[] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a,
                                            0x0b, 0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x12, 0x13, 0x14,
                                            0x15, 0x16, 0x17, 0x18, 0x19};
static const uint8_t HOOKSIG_CASE4_BODY[] = {
    0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd,
    0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd,
    0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd, 0xcd};
static const char HOOKSIG_CASE4_TAG[] = "82558a389a443c0ea4cc819899f2083a85f0faa3e578f8077a2e3ff46729665b";
static const uint8_t HOOKSIG_CASE6_KEY[] = {
    0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa,
    0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa,
    0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa,
    0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa,
    0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa,
    0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa,
    0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa,
    0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa,
    0xaa, 0xaa, 0xaa};
static const uint8_t HOOKSIG_CASE6_BODY[] = "Test Using Larger Than Block-Size Key - Hash Key First";
static const char HOOKSIG_CASE6_TAG[] = "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54";
static const uint8_t HOOKSIG_CASE7_BODY[] =
    "This is a test using a larger than block-size key and a larger than block-size data. "
    "The key needs to be hashed before being used by the HMAC algorithm.";
static const char HOOKSIG_CASE7_TAG[] = "9b09ffa71b942fcb27635fbcd5b0e944bfdc63644f0713938a7f51535c3a35e2";
static const uint8_t HOOKSIG_EMPTY_TEXT[] = "";
static const uint8_t HOOKSIG_KEY_TEXT[] = "key";
static const uint8_t HOOKSIG_ABC_TEXT[] = "abc";
static const uint8_t HOOKSIG_BODY_TEXT[] = "body";
static const uint8_t HOOKSIG_STRING_NUL[] = "sha256=";
static const char HOOKSIG_EMPTY_TAG[] = "b613679a0814d9ec772f95d778c35fc5ff1697c493715653c6c712144292c5ad";
static const char HOOKSIG_EMPTY_KEY_TAG[] = "fd7adb152c05ef80dccf50a1fa4c05d5a3ec6da95575fc312ae7c5d091836351";
static const char HOOKSIG_EMPTY_BODY_TAG[] = "5d5d139563c95b5967b9bd9a8c9b233a9dedb45072794cd232dc1b74832607d0";
static const char HOOKSIG_KEY_BODY_TAG[] = "515aae133b435d4000956731f68ae5cf5eb85d4f0dc6a546d2bfcd3595ec1ae1";

typedef struct hooksig_check_vector_t {
    hooksig_bytes_t key;
    hooksig_bytes_t body;
    const char *tag_hex;
} hooksig_check_vector_t;

static void hooksig_check_test_make_header(const char *tag_hex, uint8_t *header) {
    memcpy(header, "sha256=", PREFIX_BYTES);
    memcpy(header + PREFIX_BYTES, tag_hex, HEX_BYTES);
}

static void hooksig_check_test_expect(ctest_t *test, const hooksig_check_vector_t *vector, hooksig_rc_t wanted) {
    uint8_t header[HEADER_BYTES];
    hooksig_check_test_make_header(vector->tag_hex, header);
    hooksig_bytes_t value = {header, HEADER_BYTES};
    CHECK_EQ_I64(test, hooksig_check(value, vector->key, vector->body), wanted);
}

static void hooksig_check_test_expect_header(ctest_t *test, hooksig_bytes_t header, hooksig_rc_t wanted) {
    hooksig_bytes_t key = {HOOKSIG_CASE2_KEY, sizeof HOOKSIG_CASE2_KEY - 1};
    hooksig_bytes_t body = {HOOKSIG_CASE2_BODY, sizeof HOOKSIG_CASE2_BODY - 1};
    CHECK_EQ_I64(test, hooksig_check(header, key, body), wanted);
}

static void hooksig_check_test_result_codes_are_pinned(ctest_t *test) {
    CHECK_EQ_I64(test, HOOKSIG_OK, 0);
    CHECK_EQ_I64(test, HOOKSIG_MALFORMED, 1);
    CHECK_EQ_I64(test, HOOKSIG_MISMATCH, 2);
    CHECK_EQ_I64(test, HOOKSIG_ANSWER, 3);
    CHECK_EQ_I64(test, HOOKSIG_NOT_SUBSCRIBE, 4);
    CHECK_EQ_I64(test, HOOKSIG_TOKEN_MISMATCH, 5);
    CHECK_EQ_I64(test, HOOKSIG_MISSING, 6);
    CHECK_EQ_I64(test, HOOKSIG_REPEATED, 7);
    CHECK_EQ_I64(test, HOOKSIG_TOO_LONG, 8);
    CHECK_EQ_I64(test, HOOKSIG_BAD_BYTES, 9);
}

static void hooksig_check_test_rfc4231_vectors_are_accepted(ctest_t *test) {
    const hooksig_check_vector_t vectors[] = {
        {{HOOKSIG_CASE1_KEY, sizeof HOOKSIG_CASE1_KEY}, {HOOKSIG_CASE1_BODY, sizeof HOOKSIG_CASE1_BODY - 1},
         HOOKSIG_CASE1_TAG},
        {{HOOKSIG_CASE2_KEY, sizeof HOOKSIG_CASE2_KEY - 1}, {HOOKSIG_CASE2_BODY, sizeof HOOKSIG_CASE2_BODY - 1},
         HOOKSIG_CASE2_TAG},
        {{HOOKSIG_CASE3_KEY, sizeof HOOKSIG_CASE3_KEY}, {HOOKSIG_CASE3_BODY, sizeof HOOKSIG_CASE3_BODY},
         HOOKSIG_CASE3_TAG},
        {{HOOKSIG_CASE4_KEY, sizeof HOOKSIG_CASE4_KEY}, {HOOKSIG_CASE4_BODY, sizeof HOOKSIG_CASE4_BODY},
         HOOKSIG_CASE4_TAG},
        {{HOOKSIG_CASE6_KEY, sizeof HOOKSIG_CASE6_KEY}, {HOOKSIG_CASE6_BODY, sizeof HOOKSIG_CASE6_BODY - 1},
         HOOKSIG_CASE6_TAG},
        {{HOOKSIG_CASE6_KEY, sizeof HOOKSIG_CASE6_KEY}, {HOOKSIG_CASE7_BODY, sizeof HOOKSIG_CASE7_BODY - 1},
         HOOKSIG_CASE7_TAG},
    };
    for (size_t index = 0; index < sizeof vectors / sizeof vectors[0]; index++) {
        hooksig_check_test_expect(test, &vectors[index], HOOKSIG_OK);
    }
}

static void hooksig_check_test_hex_case_is_accepted_for_digits(ctest_t *test) {
    hooksig_check_vector_t lower = {{HOOKSIG_CASE2_KEY, sizeof HOOKSIG_CASE2_KEY - 1},
                                    {HOOKSIG_CASE2_BODY, sizeof HOOKSIG_CASE2_BODY - 1}, HOOKSIG_CASE2_TAG};
    hooksig_check_vector_t upper = {{HOOKSIG_CASE2_KEY, sizeof HOOKSIG_CASE2_KEY - 1},
                                    {HOOKSIG_CASE2_BODY, sizeof HOOKSIG_CASE2_BODY - 1}, HOOKSIG_CASE2_TAG_UPPER};
    hooksig_check_vector_t mixed = {{HOOKSIG_CASE2_KEY, sizeof HOOKSIG_CASE2_KEY - 1},
                                    {HOOKSIG_CASE2_BODY, sizeof HOOKSIG_CASE2_BODY - 1}, HOOKSIG_CASE2_TAG_MIXED};
    hooksig_check_test_expect(test, &lower, HOOKSIG_OK);
    hooksig_check_test_expect(test, &upper, HOOKSIG_OK);
    hooksig_check_test_expect(test, &mixed, HOOKSIG_OK);
}

static void hooksig_check_test_empty_key_and_body_are_accepted(ctest_t *test) {
    hooksig_check_vector_t both_null = {{NULL, 0}, {NULL, 0}, HOOKSIG_EMPTY_TAG};
    hooksig_check_vector_t key_empty = {{NULL, 0}, {HOOKSIG_ABC_TEXT, 3}, HOOKSIG_EMPTY_KEY_TAG};
    hooksig_check_vector_t body_empty = {{HOOKSIG_KEY_TEXT, 3}, {NULL, 0}, HOOKSIG_EMPTY_BODY_TAG};
    hooksig_check_vector_t both_pointer = {{HOOKSIG_EMPTY_TEXT, 0}, {HOOKSIG_EMPTY_TEXT, 0}, HOOKSIG_EMPTY_TAG};
    hooksig_check_vector_t neither_empty = {{HOOKSIG_KEY_TEXT, 3}, {HOOKSIG_BODY_TEXT, 4}, HOOKSIG_KEY_BODY_TAG};
    hooksig_check_test_expect(test, &both_null, HOOKSIG_OK);
    hooksig_check_test_expect(test, &key_empty, HOOKSIG_OK);
    hooksig_check_test_expect(test, &body_empty, HOOKSIG_OK);
    hooksig_check_test_expect(test, &both_pointer, HOOKSIG_OK);
    hooksig_check_test_expect(test, &neither_empty, HOOKSIG_OK);
}

static void hooksig_check_test_body_bit_flip_is_mismatch(ctest_t *test) {
    uint8_t body[sizeof HOOKSIG_CASE2_BODY - 1];
    memcpy(body, HOOKSIG_CASE2_BODY, sizeof body);
    hooksig_check_vector_t vector = {{HOOKSIG_CASE2_KEY, sizeof HOOKSIG_CASE2_KEY - 1},
                                     {body, sizeof body}, HOOKSIG_CASE2_TAG};
    for (size_t byte_index = 0; byte_index < sizeof body; byte_index++) {
        for (uint32_t bit = 0; bit < 8; bit++) {
            uint8_t mask = 1;
            mask <<= bit;
            body[byte_index] ^= mask;
            hooksig_check_test_expect(test, &vector, HOOKSIG_MISMATCH);
            body[byte_index] ^= mask;
        }
    }
    hooksig_check_test_expect(test, &vector, HOOKSIG_OK);
}

static void hooksig_check_test_key_bit_flip_is_mismatch(ctest_t *test) {
    uint8_t key[sizeof HOOKSIG_CASE2_KEY - 1];
    memcpy(key, HOOKSIG_CASE2_KEY, sizeof key);
    hooksig_check_vector_t vector = {{key, sizeof key}, {HOOKSIG_CASE2_BODY, sizeof HOOKSIG_CASE2_BODY - 1},
                                     HOOKSIG_CASE2_TAG};
    for (size_t byte_index = 0; byte_index < sizeof key; byte_index++) {
        for (uint32_t bit = 0; bit < 8; bit++) {
            uint8_t mask = 1;
            mask <<= bit;
            key[byte_index] ^= mask;
            hooksig_check_test_expect(test, &vector, HOOKSIG_MISMATCH);
            key[byte_index] ^= mask;
        }
    }
    hooksig_check_test_expect(test, &vector, HOOKSIG_OK);
}

static void hooksig_check_test_tag_change_is_mismatch(ctest_t *test) {
    char tag_hex[HEX_BYTES];
    memcpy(tag_hex, HOOKSIG_CASE2_TAG, HEX_BYTES);
    hooksig_check_vector_t vector = {{HOOKSIG_CASE2_KEY, sizeof HOOKSIG_CASE2_KEY - 1},
                                     {HOOKSIG_CASE2_BODY, sizeof HOOKSIG_CASE2_BODY - 1}, tag_hex};
    for (size_t index = 0; index < HEX_BYTES; index++) {
        char saved = tag_hex[index];
        tag_hex[index] = saved == '0' ? '1' : '0';
        hooksig_check_test_expect(test, &vector, HOOKSIG_MISMATCH);
        tag_hex[index] = saved;
    }
    hooksig_check_test_expect(test, &vector, HOOKSIG_OK);
}

static void hooksig_check_test_malformed_prefix_and_length(ctest_t *test) {
    uint8_t header[HEADER_BYTES + 1];
    hooksig_check_test_make_header(HOOKSIG_CASE2_TAG, header);
    header[HEADER_BYTES] = '0';
    hooksig_check_test_expect_header(test, (hooksig_bytes_t){NULL, 0}, HOOKSIG_MALFORMED);
    hooksig_check_test_expect_header(test, (hooksig_bytes_t){NULL, HEADER_BYTES}, HOOKSIG_MALFORMED);
    hooksig_check_test_expect_header(test, (hooksig_bytes_t){header, 0}, HOOKSIG_MALFORMED);
    hooksig_check_test_expect_header(test, (hooksig_bytes_t){header, HEADER_BYTES - 1}, HOOKSIG_MALFORMED);
    hooksig_check_test_expect_header(test, (hooksig_bytes_t){header, HEADER_BYTES + 1}, HOOKSIG_MALFORMED);
    hooksig_check_test_expect_header(test, (hooksig_bytes_t){HOOKSIG_STRING_NUL, sizeof HOOKSIG_STRING_NUL - 1},
                                     HOOKSIG_MALFORMED);
    header[0] = 'S';
    hooksig_check_test_expect_header(test, (hooksig_bytes_t){header, HEADER_BYTES}, HOOKSIG_MALFORMED);
    header[0] = 's';
    header[3] = 'x';
    hooksig_check_test_expect_header(test, (hooksig_bytes_t){header, HEADER_BYTES}, HOOKSIG_MALFORMED);
    header[3] = '2';
    header[6] = '!';
    hooksig_check_test_expect_header(test, (hooksig_bytes_t){header, HEADER_BYTES}, HOOKSIG_MALFORMED);
}

static void hooksig_check_test_malformed_hex_digits(ctest_t *test) {
    uint8_t header[HEADER_BYTES];
    hooksig_check_test_make_header(HOOKSIG_CASE2_TAG, header);
    hooksig_check_test_expect_header(test, (hooksig_bytes_t){header, HEADER_BYTES}, HOOKSIG_OK);
    for (size_t index = 0; index < HEX_BYTES; index++) {
        uint8_t saved = header[PREFIX_BYTES + index];
        header[PREFIX_BYTES + index] = 'g';
        hooksig_check_test_expect_header(test, (hooksig_bytes_t){header, HEADER_BYTES}, HOOKSIG_MALFORMED);
        header[PREFIX_BYTES + index] = saved;
    }
    uint8_t saved = header[PREFIX_BYTES + 17];
    header[PREFIX_BYTES + 17] = 0;
    hooksig_check_test_expect_header(test, (hooksig_bytes_t){header, HEADER_BYTES}, HOOKSIG_MALFORMED);
    header[PREFIX_BYTES + 17] = ' ';
    hooksig_check_test_expect_header(test, (hooksig_bytes_t){header, HEADER_BYTES}, HOOKSIG_MALFORMED);
    header[PREFIX_BYTES + 17] = saved;
    hooksig_check_test_expect_header(test, (hooksig_bytes_t){header, HEADER_BYTES}, HOOKSIG_OK);
}

static void hooksig_check_test_null_key_and_body_rules(ctest_t *test) {
    uint8_t header[HEADER_BYTES];
    hooksig_check_test_make_header(HOOKSIG_EMPTY_TAG, header);
    hooksig_bytes_t value = {header, HEADER_BYTES};
    CHECK_EQ_I64(test, hooksig_check(value, (hooksig_bytes_t){NULL, 0}, (hooksig_bytes_t){NULL, 0}), HOOKSIG_OK);
    CHECK_EQ_I64(test, hooksig_check(value, (hooksig_bytes_t){NULL, 1}, (hooksig_bytes_t){NULL, 0}),
                 HOOKSIG_MISMATCH);
    CHECK_EQ_I64(test, hooksig_check(value, (hooksig_bytes_t){NULL, 0}, (hooksig_bytes_t){NULL, 1}),
                 HOOKSIG_MISMATCH);
    CHECK_EQ_I64(test, hooksig_check((hooksig_bytes_t){NULL, HEADER_BYTES}, (hooksig_bytes_t){NULL, 0},
                                     (hooksig_bytes_t){NULL, 0}),
                 HOOKSIG_MALFORMED);
}

CTEST_SUITE("hooksig_check",
    {"result_codes_are_pinned", hooksig_check_test_result_codes_are_pinned},
    {"rfc4231_vectors_are_accepted", hooksig_check_test_rfc4231_vectors_are_accepted},
    {"hex_case_is_accepted_for_digits", hooksig_check_test_hex_case_is_accepted_for_digits},
    {"empty_key_and_body_are_accepted", hooksig_check_test_empty_key_and_body_are_accepted},
    {"body_bit_flip_is_mismatch", hooksig_check_test_body_bit_flip_is_mismatch},
    {"key_bit_flip_is_mismatch", hooksig_check_test_key_bit_flip_is_mismatch},
    {"tag_change_is_mismatch", hooksig_check_test_tag_change_is_mismatch},
    {"malformed_prefix_and_length", hooksig_check_test_malformed_prefix_and_length},
    {"malformed_hex_digits", hooksig_check_test_malformed_hex_digits},
    {"null_key_and_body_rules", hooksig_check_test_null_key_and_body_rules})
