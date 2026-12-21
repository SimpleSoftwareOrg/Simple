#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/shared/posting_media/posting_media.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { PMEDIA_TEST_ROOM_BYTES = 9000 };

static const int64_t pmedia_test_iso_min_utc = -86340;
static const int64_t pmedia_test_iso_max_utc = 7258204739;
static unsigned char pmedia_test_fuzz_room[PMEDIA_TEST_ROOM_BYTES];

static void pmedia_test_require(bool holds) {
    if (!holds) abort();
}

static bool pmedia_test_digits_only(core_str_t text) {
    if (text.ptr == NULL || text.len == 0) return false;
    for (size_t position = 0; position < text.len; position++) {
        unsigned char byte = (unsigned char)text.ptr[position];
        if (byte < '0' || byte > '9') return false;
    }
    return true;
}

static bool pmedia_test_container_bytes_ok(const char *text, uint8_t len) {
    for (uint8_t position = 0; position < len; position++) {
        unsigned char byte = (unsigned char)text[position];
        bool letter = (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z');
        bool digit = byte >= '0' && byte <= '9';
        if (!letter && !digit && byte != '_' && byte != '-') return false;
    }
    return true;
}

static void pmedia_test_check_quota(const uint8_t *data, size_t size) {
    posting_media_quota_verdict verdict;
    core_str_t body = {(const char *)data, size};
    bool accepted = posting_media_parse_quota(body, pmedia_test_fuzz_room, sizeof pmedia_test_fuzz_room, &verdict);
    if (accepted) {
        pmedia_test_require(verdict.valid);
        pmedia_test_require(!verdict.malformed);
        pmedia_test_require((uint64_t)verdict.used <= 4294967295u);
        pmedia_test_require((uint64_t)verdict.total <= 4294967295u);
    } else {
        pmedia_test_require(!verdict.valid);
    }
}

static void pmedia_test_check_iso(const uint8_t *data, size_t size) {
    int64_t utc = 0;
    core_str_t text = {(const char *)data, size};
    if (posting_media_parse_iso_utc(text, &utc)) {
        pmedia_test_require(utc >= pmedia_test_iso_min_utc);
        pmedia_test_require(utc <= pmedia_test_iso_max_utc);
    }
}

static void pmedia_test_check_u32(const uint8_t *data, size_t size) {
    uint32_t value = 0;
    core_str_t text = {(const char *)data, size};
    bool accepted = posting_media_parse_u32(text, &value);
    if (accepted) {
        pmedia_test_require(pmedia_test_digits_only(text));
        pmedia_test_require((uint64_t)value <= 4294967295u);
    } else {
        pmedia_test_require(value == 0);
    }
}

static void pmedia_test_check_container(const uint8_t *data, size_t size) {
    uint8_t len = posting_media_to_u8(size);
    if (posting_media_container_id((const char *)data, len)) {
        pmedia_test_require(len >= 1 && len <= 31);
        pmedia_test_require(pmedia_test_container_bytes_ok((const char *)data, len));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    pmedia_test_check_quota(data, size);
    pmedia_test_check_iso(data, size);
    pmedia_test_check_u32(data, size);
    pmedia_test_check_container(data, size);
    return 0;
}
