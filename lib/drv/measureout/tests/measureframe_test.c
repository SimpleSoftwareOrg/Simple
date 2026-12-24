#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/measureout/tests/measureframe_kit.h"
#include "lib/mod/nodework/catalog/nodework_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { HEAD_BYTES = 16, MOST_BYTES = 472, ENTRY_AT = 4, ZERO_AT = 6, LOST_PLACE = 9, CLOSED_PLACE = 10, UNTOUCHED = 0xA5 };

static unsigned char frame[MOST_BYTES + 1];

static void put(size_t place, uint64_t value, size_t width) {
    for (size_t index = 0; index < width; index++) {
        frame[place + index] = (unsigned char)(value >> 8u * index & UINT8_MAX);
    }
}

static uint32_t good_frame(uint16_t place, bool most) {
    const measureframe_record record = measureframe_kit_record(place, most);
    uint32_t len = 0;
    memset(frame, 0, sizeof frame);
    return measureframe_write(frame, &len, &record) == MEASUREFRAME_OK ? len : 0u;
}

static void check_there_and_back(ctest_t *test, uint16_t place, bool most) {
    const measureframe_record record = measureframe_kit_record(place, most);
    measureframe_record back;
    uint32_t len = 0;
    CHECK_EQ_I64(test, measureframe_write(frame, &len, &record), MEASUREFRAME_OK);
    CHECK_EQ_U64(test, len, HEAD_BYTES + record.len);
    CHECK_EQ_I64(test, measureframe_read(frame, len, &back), MEASUREFRAME_OK);
    CHECK(test, back.entry == measure_library.entries[place]);
    CHECK_EQ_I64(test, back.time_us, record.time_us);
    CHECK_EQ_U64(test, back.len, record.len);
    CHECK(test, back.bytes == frame + HEAD_BYTES && memcmp(back.bytes, record.bytes, record.len) == 0);
}

static void t_every_entry_reads_back_equal(ctest_t *test) {
    CHECK_EQ_U64(test, measure_library.entry_count, MEASUREFRAME_KIT_ENTRIES);
    for (uint16_t place = 0; place < MEASUREFRAME_KIT_ENTRIES; place++) {
        check_there_and_back(test, place, false);
        check_there_and_back(test, place, true);
        CHECK(test, HEAD_BYTES + evcat_payload_max(measure_library.entries[place]) <= MEASUREFRAME_MOST_BYTES);
    }
    CHECK_EQ_U64(test, MEASUREFRAME_MOST_BYTES, MOST_BYTES);
}

static void t_a_frame_has_these_bytes(ctest_t *test) {
    static const unsigned char want[HEAD_BYTES + 16] = {32, 0, 0, 0, CLOSED_PLACE, 0, 0, 0, 2, 1, 0, 0, 0, 0, 0, 0, 1};
    measureframe_record record = measureframe_kit_record(CLOSED_PLACE, false);
    uint32_t len = 0;
    record.time_us = 258;
    CHECK_EQ_I64(test, measureframe_write(frame, &len, &record), MEASUREFRAME_OK);
    CHECK(test, len == sizeof want && memcmp(frame, want, sizeof want) == 0);
}

static void check_refused(ctest_t *test, uint32_t len, measureframe_rc want) {
    measureframe_record record = {.entry = &measure_lost_entry, .bytes = frame, .time_us = 1, .len = 1};
    CHECK_EQ_I64(test, measureframe_read(frame, len, &record), want);
    CHECK(test, record.entry == NULL && record.bytes == NULL && record.time_us == 0 && record.len == 0u);
}

static void t_a_wrong_length_is_refused(ctest_t *test) {
    uint32_t len = good_frame(LOST_PLACE, false);
    CHECK_EQ_U64(test, len, HEAD_BYTES + 24);
    check_refused(test, len - 1u, MEASUREFRAME_LENGTH);
    check_refused(test, len + 1u, MEASUREFRAME_LENGTH);
    check_refused(test, 0, MEASUREFRAME_LENGTH);
    put(0, HEAD_BYTES - 1, sizeof len);
    check_refused(test, HEAD_BYTES - 1, MEASUREFRAME_LENGTH);
    put(0, HEAD_BYTES, sizeof len);
    check_refused(test, HEAD_BYTES, MEASUREFRAME_BODY);
    put(0, MOST_BYTES, sizeof len);
    check_refused(test, MOST_BYTES, MEASUREFRAME_BODY);
    put(0, MOST_BYTES + 1, sizeof len);
    check_refused(test, MOST_BYTES + 1, MEASUREFRAME_LENGTH);
}

static void t_an_entry_of_another_catalog_is_refused(ctest_t *test) {
    measureframe_record record = measureframe_kit_record(LOST_PLACE, false);
    uint32_t len = 1;
    memset(frame, UNTOUCHED, sizeof frame);
    record.entry = &nodework_beat_entry;
    CHECK_EQ_I64(test, measureframe_write(frame, &len, &record), MEASUREFRAME_ENTRY);
    record.entry = NULL;
    CHECK_EQ_I64(test, measureframe_write(frame, &len, &record), MEASUREFRAME_ENTRY);
    CHECK(test, len == 0u && frame[0] == UNTOUCHED && memcmp(frame, frame + 1, sizeof frame - 1u) == 0);
    len = good_frame(LOST_PLACE, false);
    put(ENTRY_AT, MEASUREFRAME_KIT_ENTRIES, sizeof(uint16_t));
    check_refused(test, len, MEASUREFRAME_ENTRY);
    put(ENTRY_AT, UINT16_MAX, sizeof(uint16_t));
    check_refused(test, len, MEASUREFRAME_ENTRY);
}

static void t_a_set_zero_field_is_refused(ctest_t *test) {
    for (uint32_t bit = 0; bit < 16u; bit++) {
        uint32_t len = good_frame(LOST_PLACE, true);
        put(ZERO_AT, (uint64_t)1 << bit, sizeof(uint16_t));
        check_refused(test, len, MEASUREFRAME_ZERO);
    }
}

static void t_a_bad_body_is_neither_read_nor_written(ctest_t *test) {
    unsigned char body[sizeof(measure_lost)];
    measureframe_record record = measureframe_kit_record(LOST_PLACE, false);
    uint32_t len = good_frame(LOST_PLACE, false);
    put(HEAD_BYTES + offsetof(measure_lost, stage), MEASURE_LOST_BY_FILE + 1, 1);
    check_refused(test, len, MEASUREFRAME_BODY);
    memcpy(body, frame + HEAD_BYTES, sizeof body);
    len = good_frame(LOST_PLACE, false);
    put(HEAD_BYTES + offsetof(measure_lost, reserved), 1, 1);
    check_refused(test, len, MEASUREFRAME_BODY);
    memset(frame, UNTOUCHED, sizeof frame);
    record.bytes = body;
    CHECK_EQ_I64(test, measureframe_write(frame, &len, &record), MEASUREFRAME_BODY);
    CHECK_EQ_U64(test, len, 0);
    record.len = UINT32_MAX;
    CHECK_EQ_I64(test, measureframe_write(frame, &len, &record), MEASUREFRAME_BODY);
    CHECK(test, len == 0u && frame[0] == UNTOUCHED && memcmp(frame, frame + 1, sizeof frame - 1u) == 0);
}

CTEST_SUITE("measureframe",
            {"every_entry_reads_back_equal", t_every_entry_reads_back_equal},
            {"a_frame_has_these_bytes", t_a_frame_has_these_bytes},
            {"a_wrong_length_is_refused", t_a_wrong_length_is_refused},
            {"an_entry_of_another_catalog_is_refused", t_an_entry_of_another_catalog_is_refused},
            {"a_set_zero_field_is_refused", t_a_set_zero_field_is_refused},
            {"a_bad_body_is_neither_read_nor_written", t_a_bad_body_is_neither_read_nor_written})
