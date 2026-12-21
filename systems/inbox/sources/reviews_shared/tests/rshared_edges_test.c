#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_shared/reviews_shared.h"

static char rshared_test_account[64];
static char rshared_test_location[64];
static char rshared_test_name[128];

static bool rshared_test_name_id_lengths(size_t account_len, size_t location_len,
                                         char out_segment[REVIEWS_SHARED_SEGMENT_MAX],
                                         uint16_t *out_len) {
    static const char accounts[] = "accounts/";
    static const char locations[] = "/locations/";
    static const char reviews[] = "/reviews/";
    static const char identifier[] = "rv-1";
    size_t cursor = 0;
    reviews_shared_target target;
    memset(rshared_test_account, 'a', account_len);
    memset(rshared_test_location, 'b', location_len);
    memcpy(rshared_test_name + cursor, accounts, sizeof accounts - 1);
    cursor += sizeof accounts - 1;
    memcpy(rshared_test_name + cursor, rshared_test_account, account_len);
    cursor += account_len;
    memcpy(rshared_test_name + cursor, locations, sizeof locations - 1);
    cursor += sizeof locations - 1;
    memcpy(rshared_test_name + cursor, rshared_test_location, location_len);
    cursor += location_len;
    memcpy(rshared_test_name + cursor, reviews, sizeof reviews - 1);
    cursor += sizeof reviews - 1;
    memcpy(rshared_test_name + cursor, identifier, sizeof identifier - 1);
    cursor += sizeof identifier - 1;
    target.account = (core_str_t){rshared_test_account, account_len};
    target.location = (core_str_t){rshared_test_location, location_len};
    return reviews_shared_name_id(target, (core_str_t){rshared_test_name, cursor}, out_segment, out_len);
}

static void rshared_test_segment_accepts_one_and_128_bytes(ctest_t *test) {
    static char longest[129];
    memset(longest, 'a', sizeof longest);
    CHECK(test, reviews_shared_segment_ok(longest, 1));
    CHECK(test, reviews_shared_segment_ok(longest, 128));
    CHECK(test, !reviews_shared_segment_ok(longest, 129));
    CHECK(test, !reviews_shared_segment_ok(longest, 0));
    CHECK(test, !reviews_shared_segment_ok(NULL, 1));
    CHECK(test, !reviews_shared_segment_ok(NULL, 0));
}

static void rshared_test_segment_accepts_letters_and_digits(ctest_t *test) {
    CHECK(test, reviews_shared_segment_ok("A", 1));
    CHECK(test, reviews_shared_segment_ok("Z", 1));
    CHECK(test, reviews_shared_segment_ok("a", 1));
    CHECK(test, reviews_shared_segment_ok("z", 1));
    CHECK(test, reviews_shared_segment_ok("0", 1));
    CHECK(test, reviews_shared_segment_ok("9", 1));
    CHECK(test, reviews_shared_segment_ok("AZaz09", 6));
}

static void rshared_test_segment_accepts_punctuation(ctest_t *test) {
    CHECK(test, reviews_shared_segment_ok("a-b", 3));
    CHECK(test, reviews_shared_segment_ok("a.b", 3));
    CHECK(test, reviews_shared_segment_ok("a_b", 3));
    CHECK(test, reviews_shared_segment_ok("a~b", 3));
    CHECK(test, reviews_shared_segment_ok("AZaz09-._~", 10));
}

static void rshared_test_segment_refuses_dot_and_dot_dot(ctest_t *test) {
    CHECK(test, !reviews_shared_segment_ok(".", 1));
    CHECK(test, !reviews_shared_segment_ok("..", 2));
    CHECK(test, reviews_shared_segment_ok(".a", 2));
    CHECK(test, reviews_shared_segment_ok("a.", 2));
    CHECK(test, reviews_shared_segment_ok("...", 3));
}

static void rshared_test_segment_refuses_byte_classes(ctest_t *test) {
    static const unsigned char refused[] = {'/', '%', ' ', '@', ':', '?', '#', '+', '\\', '\n',
                                            0x00, 0x7f, 0x80, 0xff};
    for (size_t index = 0; index < sizeof refused; index++) {
        char text[3] = {'a', (char)refused[index], 'b'};
        CHECK(test, !reviews_shared_segment_ok(text, 3));
    }
}

static void rshared_test_name_id_prefix_fits_95_bytes(ctest_t *test) {
    char segment[REVIEWS_SHARED_SEGMENT_MAX];
    uint16_t length = 0;
    CHECK(test, rshared_test_name_id_lengths(33, 33, segment, &length));
    CHECK_EQ_U64(test, length, 4);
    CHECK_EQ_MEM(test, segment, 4, "rv-1", 4);
}

static void rshared_test_name_id_refuses_prefix_96_and_97_bytes(ctest_t *test) {
    char segment[REVIEWS_SHARED_SEGMENT_MAX];
    uint16_t length = 0;
    CHECK(test, !rshared_test_name_id_lengths(33, 34, segment, &length));
    CHECK(test, !rshared_test_name_id_lengths(34, 34, segment, &length));
}

CTEST_SUITE("reviews_shared_edges",
            {"segment_accepts_one_and_128_bytes", rshared_test_segment_accepts_one_and_128_bytes},
            {"segment_accepts_letters_and_digits", rshared_test_segment_accepts_letters_and_digits},
            {"segment_accepts_punctuation", rshared_test_segment_accepts_punctuation},
            {"segment_refuses_dot_and_dot_dot", rshared_test_segment_refuses_dot_and_dot_dot},
            {"segment_refuses_byte_classes", rshared_test_segment_refuses_byte_classes},
            {"name_id_prefix_fits_95_bytes", rshared_test_name_id_prefix_fits_95_bytes},
            {"name_id_refuses_prefix_96_and_97_bytes", rshared_test_name_id_refuses_prefix_96_and_97_bytes})
