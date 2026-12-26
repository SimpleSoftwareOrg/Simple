#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/hwmeter/hwevent.h"

static const int64_t test_at_ms = INT64_C(1767268800000);
static const int64_t test_max_ms = INT64_C(9223372036854775);
static const uint64_t test_all_known = UINT64_C(9007199254740991);

static hwline test_in;
static hwline test_out;
static hwevent test_event;
static unsigned char test_frame[MEASUREFRAME_MOST_BYTES];

static void hwevent_test_fill(void) {
    memset(&test_in, 0, sizeof test_in);
    test_in.at_ms = test_at_ms;
    test_in.span_ms = 1000;
    test_in.seen = 1;
    test_in.fold = HWLINE_FOLD_ONE;
    for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
        test_in.value[column] = 1000 + (int64_t)column;
    }
}

static void hwevent_test_same(ctest_t *test, const hwline *left, const hwline *right) {
    CHECK_EQ_I64(test, left->at_ms, right->at_ms);
    CHECK_EQ_U64(test, left->span_ms, right->span_ms);
    CHECK_EQ_U64(test, left->seen, right->seen);
    CHECK_EQ_I64(test, left->fold, right->fold);
    for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
        CHECK_EQ_I64(test, left->value[column], right->value[column]);
    }
}

static void hwevent_test_round(ctest_t *test, uint32_t frame_bytes) {
    measureframe_record record;
    uint32_t written = 0;
    CHECK(test, hwevent_write(&test_in, 7, &test_event, &record));
    CHECK_EQ_U64(test, measureframe_write(test_frame, &written, &record), MEASUREFRAME_OK);
    CHECK_EQ_U64(test, written, frame_bytes);
    CHECK_EQ_U64(test, measureframe_read(test_frame, written, &record), MEASUREFRAME_OK);
    CHECK(test, hwevent_read(&record, &test_out));
    hwevent_test_same(test, &test_in, &test_out);
}

static void hwevent_test_every_unknown(ctest_t *test) {
    for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
        measureframe_record record;
        hwevent_test_fill();
        test_in.value[column] = HWLINE_UNKNOWN;
        CHECK(test, hwevent_write(&test_in, 7, &test_event, &record));
        CHECK_EQ_U64(test, test_event.fixed.known, test_all_known - (UINT64_C(1) << column));
        CHECK_EQ_U64(test, test_event.fixed.count, 52);
        CHECK_EQ_U64(test, record.len, 448);
        CHECK_EQ_I64(test, record.time_us, test_at_ms * 1000);
        hwevent_test_round(test, 464);
    }
}

static void hwevent_test_all_and_none(ctest_t *test) {
    measureframe_record record;
    hwevent_test_fill();
    CHECK(test, hwevent_write(&test_in, 7, &test_event, &record));
    CHECK_EQ_U64(test, record.len, 456);
    CHECK_EQ_U64(test, test_event.fixed.count, 53);
    hwevent_test_round(test, 472);
    memset(test_in.value, UINT8_MAX, sizeof test_in.value);
    CHECK(test, hwevent_write(&test_in, 7, &test_event, &record));
    CHECK_EQ_U64(test, record.len, 32);
    CHECK_EQ_U64(test, test_event.fixed.known, 0);
    CHECK_EQ_U64(test, test_event.fixed.count, 0);
    hwevent_test_round(test, 48);
}

static void hwevent_test_zero(ctest_t *test) {
    measureframe_record record;
    hwevent_test_fill();
    memset(test_in.value, 0, sizeof test_in.value);
    CHECK(test, hwevent_write(&test_in, 7, &test_event, &record));
    CHECK_EQ_U64(test, test_event.fixed.count, 53);
    hwevent_test_round(test, 472);
}

static void hwevent_test_label(ctest_t *test) {
    measureframe_record record;
    hwevent_test_fill();
    memset(&test_out, 0, sizeof test_out);
    memcpy(test_out.machine, "box", 3);
    test_out.machine_len = 3;
    CHECK(test, hwevent_write(&test_in, 7, &test_event, &record));
    CHECK(test, hwevent_read(&record, &test_out));
    CHECK_EQ_MEM(test, test_out.machine, test_out.machine_len, "box", 3);
}

static void hwevent_test_time_borders(ctest_t *test) {
    measureframe_record record;
    hwevent_test_fill();
    test_in.at_ms = 0;
    CHECK(test, hwevent_write(&test_in, 7, &test_event, &record));
    CHECK_EQ_I64(test, record.time_us, 0);
    test_in.at_ms = test_max_ms;
    CHECK(test, hwevent_write(&test_in, 7, &test_event, &record));
    CHECK_EQ_I64(test, record.time_us, test_max_ms * 1000);
    test_in.at_ms = test_max_ms + 1;
    CHECK(test, !hwevent_write(&test_in, 7, &test_event, &record));
    CHECK(test, record.entry == NULL && record.len == 0);
    test_in.at_ms = -1;
    CHECK(test, !hwevent_write(&test_in, 7, &test_event, &record));
    CHECK(test, record.entry == NULL && record.len == 0);
}

static void hwevent_test_wrong_shape(ctest_t *test) {
    measureframe_record record;
    hwevent_test_fill();
    CHECK(test, hwevent_write(&test_in, 7, &test_event, &record));
    record.entry = &measure_step_entry;
    CHECK(test, !hwevent_read(&record, &test_out));
    CHECK(test, hwevent_write(&test_in, 7, &test_event, &record));
    record.len = 31;
    CHECK(test, !hwevent_read(&record, &test_out));
    CHECK(test, hwevent_write(&test_in, 7, &test_event, &record));
    record.len -= 8;
    CHECK(test, !hwevent_read(&record, &test_out));
}

static void hwevent_test_wrong(ctest_t *test) {
    measureframe_record record;
    hwevent_test_wrong_shape(test);
    CHECK(test, hwevent_write(&test_in, 7, &test_event, &record));
    test_event.fixed.known = UINT64_C(1) << HWLINE_VALUES;
    test_event.fixed.count = 1;
    record.len = 40;
    CHECK(test, !hwevent_read(&record, &test_out));
    CHECK(test, hwevent_write(&test_in, 7, &test_event, &record));
    test_event.fixed.count++;
    CHECK(test, !hwevent_read(&record, &test_out));
    CHECK(test, hwevent_write(&test_in, 7, &test_event, &record));
    test_event.fixed.fold = 0;
    CHECK(test, !hwevent_read(&record, &test_out));
    test_event.fixed.fold = 5;
    CHECK(test, !hwevent_read(&record, &test_out));
}

CTEST_SUITE(
    "hwevent",
    {"every_column_unknown_once", hwevent_test_every_unknown},
    {"all_known_and_none_known", hwevent_test_all_and_none},
    {"a_zero_is_no_unknown", hwevent_test_zero},
    {"the_label_is_left_alone", hwevent_test_label},
    {"the_time_has_borders", hwevent_test_time_borders},
    {"a_wrong_record_is_refused", hwevent_test_wrong})
