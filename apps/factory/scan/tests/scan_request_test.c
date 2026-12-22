#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/factory/scan/scan_report.h"
#include "systems/factory_work/run/publish/publish.h"

_Static_assert((int)SCAN_REPORT_MAX >= (int)PUBLISH_REQUEST_MAX, "the scan takes every request that is composed");

static const uint8_t hash[PUBLISH_HASH_BYTES] = {0x12, 0x34, 0xab, 0xcd};
static const char marked_key[] = "made-up-key?0123456789ab?cdefghijklm";
static const char marked_report[] = "{\"checks\":[{\"command\":\"made-up-key~0123456789ab`cdefghijklm\",\"result\":\"passed\"}]}";
static scan_key key;
static scan_room decoded;
static report_reader reader;
static report agent;
static patch_sum sum;
static publish_room room;

static uint8_t scanned(const char *text, size_t len) {
    return scan_report(&key, &decoded, (const unsigned char *)text, len);
}

static size_t composed(const char *title, const report *from) {
    publish_card card = {.run_id = 1234u, .issue = 576u, .title = title, .title_len = strlen(title) & UINT32_MAX,
                         .hash = hash, .sum = &sum, .agent = from};
    return publish_request(&card, &room);
}

static uint8_t scanned_request(const char *title) {
    size_t len = composed(title, NULL);
    return len == 0u ? UINT8_MAX : scanned(room.text, len);
}

static void t_a_letter_that_the_request_replaces_does_not_hide_the_key(ctest_t *test) {
    size_t len;
    CHECK(test, scan_key_take((const unsigned char *)marked_key, sizeof marked_key - 1u, &key));
    CHECK_EQ_U64(test, scanned(marked_report, sizeof marked_report - 1u), SCAN_CLEAN);
    CHECK(test, report_read(&reader, (const unsigned char *)marked_report, sizeof marked_report - 1u, &agent));
    len = composed("README: name the licence", &agent);
    CHECK(test, len > 0u && strstr(room.text, marked_key) != NULL);
    CHECK_EQ_U64(test, scanned(room.text, len), SCAN_FOUND);
}

static void t_a_title_with_the_key_is_found(ctest_t *test) {
    CHECK(test, scan_key_take((const unsigned char *)"made-up\"key/0123456789", 22u, &key));
    CHECK_EQ_U64(test, scanned_request("README: made-up\"key/0123456789"), SCAN_FOUND);
    CHECK_EQ_U64(test, scanned_request("README: name the licence"), SCAN_CLEAN);
}

CTEST_SUITE("scan_request",
            {"a_letter_that_the_request_replaces_does_not_hide_the_key", t_a_letter_that_the_request_replaces_does_not_hide_the_key},
            {"a_title_with_the_key_is_found", t_a_title_with_the_key_is_found})
