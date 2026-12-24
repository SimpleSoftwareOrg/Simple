#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/nodeframe/tests/framekit.h"

enum { HEAD_BYTES = 8, MOST_BYTES = 4096, ENTRY_AT = 4, ZERO_AT = 6, CATALOG_ENTRIES = 11, UNTOUCHED = 0xA5 };

static unsigned char body_bytes[FRAMEKIT_BODY_BYTES];
static unsigned char frame[MOST_BYTES + 1];

static const ev_entry *const travellers[FRAMEKIT_ENTRIES] = {
    &nodework_report_entry, &nodework_want_entry, &nodework_refused_entry, &nodework_beat_entry};

static void put(size_t place, uint64_t value, size_t width) {
    for (size_t index = 0; index < width; index++) {
        frame[place + index] = (unsigned char)(value >> 8u * index & UINT8_MAX);
    }
}

static void check_there_and_back(ctest_t *test, uint16_t entry, uint32_t bytes) {
    const nodeframe_body body = {.bytes = body_bytes, .len = bytes, .entry = entry};
    nodeframe_body back;
    uint32_t len = 0;
    CHECK_EQ_I64(test, nodeframe_write(frame, &len, &body), NODEFRAME_OK);
    CHECK_EQ_U64(test, len, HEAD_BYTES + bytes);
    CHECK_EQ_I64(test, nodeframe_read(frame, len, &back), NODEFRAME_OK);
    CHECK_EQ_U64(test, back.entry, entry);
    CHECK(test, nodework_library.entries[back.entry] == travellers[entry]);
    CHECK_EQ_U64(test, back.len, bytes);
    CHECK(test, back.bytes == frame + HEAD_BYTES && memcmp(back.bytes, body_bytes, bytes) == 0);
}

static void t_a_written_frame_reads_back_equal(ctest_t *test) {
    for (uint16_t entry = 0; entry < FRAMEKIT_ENTRIES; entry++) {
        check_there_and_back(test, entry, framekit_least(body_bytes, entry));
        check_there_and_back(test, entry, framekit_most(body_bytes, entry));
    }
}

static void t_a_frame_has_these_bytes(ctest_t *test) {
    static const unsigned char want[HEAD_BYTES + 24] = {32, 0, 0, 0, 2, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1};
    const nodeframe_body body = {.bytes = body_bytes, .len = framekit_least(body_bytes, NODEFRAME_REFUSED), .entry = NODEFRAME_REFUSED};
    uint32_t len = 0;
    CHECK_EQ_I64(test, nodeframe_write(frame, &len, &body), NODEFRAME_OK);
    CHECK(test, len == sizeof want && memcmp(frame, want, sizeof want) == 0);
}

static uint32_t good_frame(uint16_t entry) {
    const nodeframe_body body = {.bytes = body_bytes, .len = framekit_most(body_bytes, entry), .entry = entry};
    uint32_t len = 0;
    memset(frame, 0, sizeof frame);
    return nodeframe_write(frame, &len, &body) == NODEFRAME_OK ? len : 0u;
}

static void check_refused(ctest_t *test, uint32_t len, nodeframe_rc want) {
    nodeframe_body body = {.bytes = frame, .len = 1, .entry = 1};
    CHECK_EQ_I64(test, nodeframe_read(frame, len, &body), want);
    CHECK(test, body.bytes == NULL && body.len == 0u && body.entry == 0u);
}

static void t_a_wrong_length_is_refused(ctest_t *test) {
    uint32_t len = good_frame(NODEFRAME_BEAT);
    CHECK_EQ_U64(test, len, HEAD_BYTES + 48);
    check_refused(test, len - 1u, NODEFRAME_LENGTH);
    check_refused(test, len + 1u, NODEFRAME_LENGTH);
    check_refused(test, 0, NODEFRAME_LENGTH);
    put(0, HEAD_BYTES - 1, sizeof len);
    check_refused(test, HEAD_BYTES - 1, NODEFRAME_LENGTH);
    put(0, HEAD_BYTES, sizeof len);
    check_refused(test, HEAD_BYTES, NODEFRAME_BODY);
    put(0, MOST_BYTES, sizeof len);
    check_refused(test, MOST_BYTES, NODEFRAME_BODY);
    put(0, MOST_BYTES + 1, sizeof len);
    check_refused(test, MOST_BYTES + 1, NODEFRAME_LENGTH);
}

static void t_an_entry_that_may_not_travel_is_refused(ctest_t *test) {
    nodeframe_body body = {.bytes = body_bytes, .len = framekit_least(body_bytes, NODEFRAME_BEAT)};
    uint32_t len = 0;
    CHECK_EQ_U64(test, nodework_library.entry_count, CATALOG_ENTRIES);
    for (uint16_t entry = FRAMEKIT_ENTRIES; entry <= CATALOG_ENTRIES; entry++) {
        len = good_frame(NODEFRAME_BEAT);
        put(ENTRY_AT, entry, sizeof entry);
        check_refused(test, len, NODEFRAME_ENTRY);
        body.entry = entry;
        CHECK_EQ_I64(test, nodeframe_write(frame, &len, &body), NODEFRAME_ENTRY);
        CHECK_EQ_U64(test, len, 0);
    }
    len = good_frame(NODEFRAME_BEAT);
    put(ENTRY_AT, UINT16_MAX, sizeof body.entry);
    check_refused(test, len, NODEFRAME_ENTRY);
}

static void t_a_set_zero_field_is_refused(ctest_t *test) {
    for (uint32_t bit = 0; bit < 16u; bit++) {
        uint32_t len = good_frame(NODEFRAME_WANT);
        put(ZERO_AT, (uint64_t)1 << bit, sizeof(uint16_t));
        check_refused(test, len, NODEFRAME_ZERO);
    }
}

static void t_a_bad_body_is_refused(ctest_t *test) {
    const size_t last_try = HEAD_BYTES + FRAMEKIT_BODY_BYTES - FRAMEKIT_TRY_BYTES;
    uint32_t len = good_frame(NODEFRAME_REPORT);
    put(last_try + offsetof(nodework_seen, reserved), 1, 1);
    check_refused(test, len, NODEFRAME_BODY);
    len = good_frame(NODEFRAME_REPORT);
    put(last_try + offsetof(nodework_seen, phase), 4, 1);
    check_refused(test, len, NODEFRAME_BODY);
    len = good_frame(NODEFRAME_REPORT);
    put(HEAD_BYTES + offsetof(nodework_report, count), FRAMEKIT_TRIES - 1, 1);
    check_refused(test, len, NODEFRAME_BODY);
    len = good_frame(NODEFRAME_REFUSED);
    put(ENTRY_AT, NODEFRAME_BEAT, sizeof(uint16_t));
    check_refused(test, len, NODEFRAME_BODY);
}

static void t_a_bad_body_is_not_written(ctest_t *test) {
    nodeframe_body body = {.bytes = body_bytes, .len = framekit_most(body_bytes, NODEFRAME_BEAT), .entry = NODEFRAME_BEAT};
    uint32_t len = 1;
    memset(frame, UNTOUCHED, sizeof frame);
    body_bytes[offsetof(nodework_beat, node)] = 24;
    CHECK_EQ_I64(test, nodeframe_write(frame, &len, &body), NODEFRAME_BODY);
    CHECK_EQ_U64(test, len, 0);
    len = 1;
    body.len = UINT32_MAX;
    CHECK_EQ_I64(test, nodeframe_write(frame, &len, &body), NODEFRAME_BODY);
    CHECK_EQ_U64(test, len, 0);
    CHECK(test, frame[0] == UNTOUCHED && memcmp(frame, frame + 1, sizeof frame - 1u) == 0);
}

CTEST_SUITE("nodeframe",
            {"a_written_frame_reads_back_equal", t_a_written_frame_reads_back_equal},
            {"a_frame_has_these_bytes", t_a_frame_has_these_bytes},
            {"a_wrong_length_is_refused", t_a_wrong_length_is_refused},
            {"an_entry_that_may_not_travel_is_refused", t_an_entry_that_may_not_travel_is_refused},
            {"a_set_zero_field_is_refused", t_a_set_zero_field_is_refused},
            {"a_bad_body_is_refused", t_a_bad_body_is_refused},
            {"a_bad_body_is_not_written", t_a_bad_body_is_not_written})
