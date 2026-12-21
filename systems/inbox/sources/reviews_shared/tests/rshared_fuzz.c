#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/inbox/sources/reviews_shared/reviews_shared.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    RSHARED_TEST_ACCOUNT_MAX = 128,
    RSHARED_TEST_LOCATION_MAX = 128,
    RSHARED_TEST_TAIL_MAX = 128,
    RSHARED_TEST_NAME_MAX = 512
};

static const uint8_t *rshared_test_source;
static size_t rshared_test_size;
static char rshared_test_account[RSHARED_TEST_ACCOUNT_MAX];
static char rshared_test_location[RSHARED_TEST_LOCATION_MAX];
static char rshared_test_name[RSHARED_TEST_NAME_MAX];
static char rshared_test_segment[REVIEWS_SHARED_SEGMENT_MAX];

static void rshared_test_require(bool holds) {
    if (!holds) abort();
}

static void rshared_test_fill(char *destination, size_t length, size_t start) {
    for (size_t position = 0; position < length; position++) {
        destination[position] = (char)rshared_test_source[(start + position) % rshared_test_size];
    }
}

static bool rshared_test_letter_ok(unsigned char byte) {
    bool upper = byte >= 'A' && byte <= 'Z';
    bool lower = byte >= 'a' && byte <= 'z';
    return upper || lower;
}

static bool rshared_test_digit_ok(unsigned char byte) {
    return byte >= '0' && byte <= '9';
}

static bool rshared_test_punctuation_ok(unsigned char byte) {
    if (byte == '-') return true;
    if (byte == '.') return true;
    if (byte == '_') return true;
    return byte == '~';
}

static bool rshared_test_byte_ok(unsigned char byte) {
    if (rshared_test_letter_ok(byte)) return true;
    if (rshared_test_digit_ok(byte)) return true;
    return rshared_test_punctuation_ok(byte);
}

static bool rshared_test_dots_bad(const char *bytes, size_t length) {
    if (length == 1 && bytes[0] == '.') return true;
    if (length == 2 && bytes[0] == '.' && bytes[1] == '.') return true;
    return false;
}

static bool rshared_test_lawful(const char *bytes, size_t length) {
    if (length < 1 || length > REVIEWS_SHARED_SEGMENT_MAX) return false;
    if (rshared_test_dots_bad(bytes, length)) return false;
    for (size_t position = 0; position < length; position++) {
        if (!rshared_test_byte_ok((unsigned char)bytes[position])) return false;
    }
    return true;
}

static size_t rshared_test_build_name(size_t account_len, size_t location_len, size_t tail_len) {
    static const char accounts[] = "accounts/";
    static const char locations[] = "/locations/";
    static const char reviews[] = "/reviews/";
    size_t cursor = 0;
    rshared_test_fill(rshared_test_account, account_len, 3);
    rshared_test_fill(rshared_test_location, location_len, 3 + account_len);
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
    rshared_test_fill(rshared_test_name + cursor, tail_len, 3 + account_len + location_len);
    return cursor + tail_len;
}

static void rshared_test_check_name(size_t account_len, size_t location_len, size_t tail_len) {
    reviews_shared_target target;
    core_str_t name;
    size_t name_len = rshared_test_build_name(account_len, location_len, tail_len);
    uint16_t segment_len = 0;
    target.account = (core_str_t){rshared_test_account, account_len};
    target.location = (core_str_t){rshared_test_location, location_len};
    name = (core_str_t){rshared_test_name, name_len};
    if (!reviews_shared_name_id(target, name, rshared_test_segment, &segment_len)) return;
    rshared_test_require(segment_len >= 1 && segment_len <= REVIEWS_SHARED_SEGMENT_MAX);
    rshared_test_require(rshared_test_lawful(rshared_test_segment, segment_len));
    rshared_test_require(reviews_shared_segment_ok(rshared_test_segment, segment_len));
    rshared_test_require(name_len >= segment_len);
    rshared_test_require(memcmp(name.ptr + name_len - segment_len, rshared_test_segment, segment_len) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t account_len;
    size_t location_len;
    size_t tail_len;
    if (data == NULL || size < 3) return 0;
    rshared_test_source = data;
    rshared_test_size = size;
    account_len = data[0] % (RSHARED_TEST_ACCOUNT_MAX + 1);
    location_len = data[1] % (RSHARED_TEST_LOCATION_MAX + 1);
    tail_len = data[2] % (RSHARED_TEST_TAIL_MAX + 1);
    rshared_test_check_name(account_len, location_len, tail_len);
    return 0;
}
