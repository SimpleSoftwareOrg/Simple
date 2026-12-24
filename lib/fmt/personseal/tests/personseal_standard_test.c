#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/personseal/personseal.h"
#include "lib/fmt/personseal/tests/personseal_kit.h"
#include "mbedtls/chachapoly.h"

static const uint8_t standard_text[] = {
    0x4c, 0x61, 0x64, 0x69, 0x65, 0x73, 0x20, 0x61, 0x6e, 0x64, 0x20, 0x47, 0x65, 0x6e, 0x74, 0x6c,
    0x65, 0x6d, 0x65, 0x6e, 0x20, 0x6f, 0x66, 0x20, 0x74, 0x68, 0x65, 0x20, 0x63, 0x6c, 0x61, 0x73,
    0x73, 0x20, 0x6f, 0x66, 0x20, 0x27, 0x39, 0x39, 0x3a, 0x20, 0x49, 0x66, 0x20, 0x49, 0x20, 0x63,
    0x6f, 0x75, 0x6c, 0x64, 0x20, 0x6f, 0x66, 0x66, 0x65, 0x72, 0x20, 0x79, 0x6f, 0x75, 0x20, 0x6f,
    0x6e, 0x6c, 0x79, 0x20, 0x6f, 0x6e, 0x65, 0x20, 0x74, 0x69, 0x70, 0x20, 0x66, 0x6f, 0x72, 0x20,
    0x74, 0x68, 0x65, 0x20, 0x66, 0x75, 0x74, 0x75, 0x72, 0x65, 0x2c, 0x20, 0x73, 0x75, 0x6e, 0x73,
    0x63, 0x72, 0x65, 0x65, 0x6e, 0x20, 0x77, 0x6f, 0x75, 0x6c, 0x64, 0x20, 0x62, 0x65, 0x20, 0x69,
    0x74, 0x2e};

static const uint8_t standard_covered[] = {
    0xd3, 0x1a, 0x8d, 0x34, 0x64, 0x8e, 0x60, 0xdb, 0x7b, 0x86, 0xaf, 0xbc, 0x53, 0xef, 0x7e, 0xc2,
    0xa4, 0xad, 0xed, 0x51, 0x29, 0x6e, 0x08, 0xfe, 0xa9, 0xe2, 0xb5, 0xa7, 0x36, 0xee, 0x62, 0xd6,
    0x3d, 0xbe, 0xa4, 0x5e, 0x8c, 0xa9, 0x67, 0x12, 0x82, 0xfa, 0xfb, 0x69, 0xda, 0x92, 0x72, 0x8b,
    0x1a, 0x71, 0xde, 0x0a, 0x9e, 0x06, 0x0b, 0x29, 0x05, 0xd6, 0xa5, 0xb6, 0x7e, 0xcd, 0x3b, 0x36,
    0x92, 0xdd, 0xbd, 0x7f, 0x2d, 0x77, 0x8b, 0x8c, 0x98, 0x03, 0xae, 0xe3, 0x28, 0x09, 0x1b, 0x58,
    0xfa, 0xb3, 0x24, 0xe4, 0xfa, 0xd6, 0x75, 0x94, 0x55, 0x85, 0x80, 0x8b, 0x48, 0x31, 0xd7, 0xbc,
    0x3f, 0xf4, 0xde, 0xf0, 0x8e, 0x4b, 0x7a, 0x9d, 0xe5, 0x76, 0xd2, 0x65, 0x86, 0xce, 0xc6, 0x4b,
    0x61, 0x16};

static const uint8_t standard_sum[] = {
    0x1a, 0xe1, 0x0b, 0x59, 0x4f, 0x09, 0xe2, 0x6a, 0x7e, 0x90, 0x2e, 0xcb, 0xd0, 0x60, 0x06, 0x91};

static const uint8_t standard_bound[] = {0x50, 0x51, 0x52, 0x53, 0xc0, 0xc1, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7};

static const uint8_t standard_nonce[PERSONSEAL_NONCE_BYTES] = {0x07, 0x00, 0x00, 0x00, 0x40, 0x41,
                                                               0x42, 0x43, 0x44, 0x45, 0x46, 0x47};

enum { FIRST_KEY_BYTE = 0x80, HAND_MOST = PERSONSEAL_NAME_MOST + 1 };

static bool cipher_ready(mbedtls_chachapoly_context *cipher) {
    uint8_t key[PERSONSEAL_KEY_BYTES];
    uint8_t value = FIRST_KEY_BYTE;
    for (size_t place = 0; place < sizeof key; place++) key[place] = value++;
    mbedtls_chachapoly_init(cipher);
    return mbedtls_chachapoly_setkey(cipher, key) == 0;
}

static void t_the_cipher_seals(ctest_t *test) {
    mbedtls_chachapoly_context cipher;
    uint8_t covered[sizeof standard_text];
    uint8_t sum[PERSONSEAL_SUM_BYTES];
    CHECK(test, cipher_ready(&cipher));
    CHECK_EQ_I64(test,
                 mbedtls_chachapoly_encrypt_and_tag(&cipher, sizeof standard_text, standard_nonce, standard_bound,
                                                    sizeof standard_bound, standard_text, covered, sum),
                 0);
    CHECK_EQ_MEM(test, covered, sizeof covered, standard_covered, sizeof standard_covered);
    CHECK_EQ_MEM(test, sum, sizeof sum, standard_sum, sizeof standard_sum);
    mbedtls_chachapoly_free(&cipher);
}

static void t_the_cipher_opens(ctest_t *test) {
    mbedtls_chachapoly_context cipher;
    uint8_t text[sizeof standard_covered];
    CHECK(test, cipher_ready(&cipher));
    CHECK_EQ_I64(test,
                 mbedtls_chachapoly_auth_decrypt(&cipher, sizeof standard_covered, standard_nonce, standard_bound,
                                                 sizeof standard_bound, standard_sum, standard_covered, text),
                 0);
    CHECK_EQ_MEM(test, text, sizeof text, standard_text, sizeof standard_text);
    mbedtls_chachapoly_free(&cipher);
}

static core_str_t sealed_by_hand(size_t length) {
    static const uint8_t bound[] = {'s', 'e', 'a', 'l', 'e', 'd', ' ', '1', 1, PERSONSEAL_NAME, 1, 7, 0, 0, 0};
    static uint8_t sealed[HAND_MOST + PERSONSEAL_ADDED_BYTES];
    static uint8_t text[HAND_MOST];
    uint8_t *covered = sealed + PERSONSEAL_NONCE_BYTES;
    mbedtls_chachapoly_context cipher;
    memset(text, 'n', sizeof text);
    memcpy(sealed, personseal_kit_nonce, PERSONSEAL_NONCE_BYTES);
    mbedtls_chachapoly_init(&cipher);
    bool made = mbedtls_chachapoly_setkey(&cipher, personseal_kit_key) == 0 &&
                mbedtls_chachapoly_encrypt_and_tag(&cipher, length, personseal_kit_nonce, bound, sizeof bound, text,
                                                   covered, covered + length) == 0;
    mbedtls_chachapoly_free(&cipher);
    return personseal_kit_view(sealed, made ? length + PERSONSEAL_ADDED_BYTES : 0u);
}

static void t_impossible_length(ctest_t *test) {
    personseal_label label = personseal_kit_label(PERSONSEAL_NAME);
    CHECK_EQ_I64(test, personseal_kit_open(&label, sealed_by_hand(1)), PERSONSEAL_OK);
    CHECK_EQ_I64(test, personseal_kit_open(&label, sealed_by_hand(PERSONSEAL_NAME_MOST)), PERSONSEAL_OK);
    CHECK_EQ_U64(test, personseal_kit_opened().len, PERSONSEAL_NAME_MOST);
    CHECK_EQ_I64(test, personseal_kit_open(&label, sealed_by_hand(0)), PERSONSEAL_DAMAGED);
    CHECK_EQ_I64(test, personseal_kit_open(&label, sealed_by_hand(PERSONSEAL_NAME_MOST + 1)), PERSONSEAL_DAMAGED);
    CHECK(test, personseal_kit_opened_zero());
}

CTEST_SUITE("personseal_standard", {"the_cipher_seals_the_example_of_rfc_8439", t_the_cipher_seals},
            {"the_cipher_opens_the_example_of_rfc_8439", t_the_cipher_opens},
            {"a_right_sum_does_not_excuse_an_impossible_length", t_impossible_length})
