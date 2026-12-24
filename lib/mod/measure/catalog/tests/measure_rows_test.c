#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/measure/catalog/measure_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct row_expect {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} row_expect;

typedef struct entry_expect {
    const ev_entry *entry;
    const char *name;
    const row_expect *rows;
    size_t row_count;
    uint32_t fixed_bytes;
    ev_tail_form tail;
    uint32_t tail_most;
} entry_expect;

static const row_expect figure_rows[] = {
    {"figure", EV_I64, EV_PLAIN, 0, 1, true, 0, INT64_MAX},
};

static const row_expect source_rows[] = {
    {"source", EV_U32, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"machine", EV_U32, EV_PLAIN, 4, 1, false, 0, 0},
    {"starts", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"clock_us", EV_I64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"version", EV_U8, EV_PLAIN, 24, 32, false, 0, 0},
    {"label_bytes", EV_U8, EV_TAIL_PART, 56, 1, true, 1, 64},
    {"reserved", EV_U8, EV_RESERVED, 57, 7, false, 0, 0},
};

static const row_expect machine_rows[] = {
    {"source", EV_U32, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"span_ms", EV_U32, EV_PLAIN, 4, 1, false, 0, 0},
    {"known", EV_U64, EV_PLAIN, 8, 1, true, 0, 9007199254740991},
    {"seen", EV_U32, EV_PLAIN, 16, 1, false, 0, 0},
    {"fold", EV_U8, EV_PLAIN, 20, 1, true, 1, 4},
    {"count", EV_U8, EV_TAIL_COUNT, 21, 1, true, 0, 53},
    {"reserved", EV_U8, EV_RESERVED, 22, 10, false, 0, 0},
};

static const row_expect step_rows[] = {
    {"source", EV_U32, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"system", EV_U16, EV_PLAIN, 4, 1, true, 1, 16},
    {"kind", EV_U16, EV_PLAIN, 6, 1, false, 0, 0},
    {"seq", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"begin_us", EV_I64, EV_PLAIN, 16, 1, true, 0, INT64_MAX},
    {"work_us", EV_U64, EV_PLAIN, 24, 1, true, 0, INT64_MAX},
    {"wait_us", EV_U64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"longest_us", EV_U64, EV_PLAIN, 40, 1, true, 0, INT64_MAX},
    {"steps", EV_U32, EV_PLAIN, 48, 1, true, 1, UINT32_MAX},
    {"records", EV_U32, EV_PLAIN, 52, 1, false, 0, 0},
    {"refused", EV_U32, EV_PLAIN, 56, 1, false, 0, 0},
    {"reserved", EV_U8, EV_RESERVED, 60, 4, false, 0, 0},
};

static const row_expect wire_rows[] = {
    {"source", EV_U32, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"press_number", EV_U32, EV_PLAIN, 4, 1, false, 0, 0},
    {"press_session", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"connection", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
    {"line", EV_U64, EV_PLAIN, 24, 1, true, 1, INT64_MAX},
    {"at_us", EV_I64, EV_PLAIN, 32, 1, true, 0, INT64_MAX},
    {"system", EV_U16, EV_PLAIN, 40, 1, true, 1, 16},
    {"way", EV_U8, EV_PLAIN, 42, 1, true, 1, 2},
    {"reserved", EV_U8, EV_RESERVED, 43, 13, false, 0, 0},
};

static const row_expect tap_rows[] = {
    {"source", EV_U32, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"press_number", EV_U32, EV_PLAIN, 4, 1, true, 1, UINT32_MAX},
    {"press_session", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"reacted_us", EV_I64, EV_PLAIN, 16, 1, true, -1, 600000000},
    {"sent_us", EV_I64, EV_PLAIN, 24, 1, true, -1, 600000000},
    {"answered_us", EV_I64, EV_PLAIN, 32, 1, true, -1, 600000000},
    {"drawn_us", EV_I64, EV_PLAIN, 40, 1, true, -1, 600000000},
    {"result", EV_U8, EV_PLAIN, 48, 1, true, 1, 4},
    {"screen_bytes", EV_U8, EV_TAIL_PART, 49, 1, true, 1, 80},
    {"element_bytes", EV_U8, EV_TAIL_PART, 50, 1, true, 0, 80},
    {"reserved", EV_U8, EV_RESERVED, 51, 21, false, 0, 0},
};

static const row_expect visit_rows[] = {
    {"source", EV_U32, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"phase", EV_U8, EV_PLAIN, 4, 1, true, 1, 2},
    {"role", EV_U8, EV_PLAIN, 5, 1, false, 0, 0},
    {"platform", EV_U8, EV_PLAIN, 6, 1, true, 0, 5},
    {"browser", EV_U8, EV_PLAIN, 7, 1, true, 0, 6},
    {"visit", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"mark", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"length_s", EV_U32, EV_PLAIN, 24, 1, true, 0, 86400},
    {"browser_version", EV_U16, EV_PLAIN, 28, 1, false, 0, 0},
    {"width_tens", EV_U16, EV_PLAIN, 30, 1, false, 0, 0},
    {"height_tens", EV_U16, EV_PLAIN, 32, 1, false, 0, 0},
    {"brand_bytes", EV_U8, EV_TAIL_PART, 34, 1, true, 0, 32},
    {"reserved", EV_U8, EV_RESERVED, 35, 13, false, 0, 0},
};

static const row_expect seen_rows[] = {
    {"source", EV_U32, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"place", EV_U32, EV_PLAIN, 4, 1, true, 1, UINT32_MAX},
    {"visit", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"what", EV_U8, EV_PLAIN, 16, 1, true, 1, 2},
    {"screen_bytes", EV_U8, EV_TAIL_PART, 17, 1, true, 1, 80},
    {"element_bytes", EV_U8, EV_TAIL_PART, 18, 1, true, 0, 80},
    {"reserved", EV_U8, EV_RESERVED, 19, 13, false, 0, 0},
};

static const row_expect trouble_rows[] = {
    {"source", EV_U32, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"place", EV_U32, EV_PLAIN, 4, 1, true, 1, UINT32_MAX},
    {"visit", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"what", EV_U8, EV_PLAIN, 16, 1, true, 1, 7},
    {"screen_bytes", EV_U8, EV_TAIL_PART, 17, 1, true, 1, 80},
    {"element_bytes", EV_U8, EV_TAIL_PART, 18, 1, true, 0, 80},
    {"touched", EV_U8, EV_PLAIN, 19, 1, false, 0, 0},
    {"reserved", EV_U8, EV_RESERVED, 20, 12, false, 0, 0},
};

static const row_expect count_rows[] = {
    {"source", EV_U32, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"span_ms", EV_U32, EV_PLAIN, 4, 1, false, 0, 0},
    {"cases", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
    {"total", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"name_bytes", EV_U8, EV_TAIL_PART, 24, 1, true, 1, 32},
    {"reserved", EV_U8, EV_RESERVED, 25, 7, false, 0, 0},
};

static const row_expect lost_rows[] = {
    {"source", EV_U32, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"stage", EV_U8, EV_PLAIN, 4, 1, true, 1, 3},
    {"reserved", EV_U8, EV_RESERVED, 5, 3, false, 0, 0},
    {"dropped", EV_U64, EV_PLAIN, 8, 1, true, 1, INT64_MAX},
    {"total", EV_U64, EV_PLAIN, 16, 1, true, 1, INT64_MAX},
};

static const row_expect closed_rows[] = {
    {"source", EV_U32, EV_PLAIN, 0, 1, true, 1, UINT32_MAX},
    {"reserved", EV_U8, EV_RESERVED, 4, 4, false, 0, 0},
    {"records", EV_U64, EV_PLAIN, 8, 1, false, 0, 0},
};

static const entry_expect entries[] = {
    {&measure_source_entry, "measure.source", source_rows, sizeof source_rows / sizeof source_rows[0], 64, EV_TAIL_TEXT, 64},
    {&measure_machine_entry, "measure.machine", machine_rows, sizeof machine_rows / sizeof machine_rows[0], 32, EV_TAIL_RECORDS, 424},
    {&measure_step_entry, "measure.step", step_rows, sizeof step_rows / sizeof step_rows[0], 64, EV_TAIL_NONE, 0},
    {&measure_wire_entry, "measure.wire", wire_rows, sizeof wire_rows / sizeof wire_rows[0], 56, EV_TAIL_NONE, 0},
    {&measure_tap_entry, "measure.tap", tap_rows, sizeof tap_rows / sizeof tap_rows[0], 72, EV_TAIL_TEXT, 160},
    {&measure_visit_entry, "measure.visit", visit_rows, sizeof visit_rows / sizeof visit_rows[0], 48, EV_TAIL_TEXT, 32},
    {&measure_seen_entry, "measure.seen", seen_rows, sizeof seen_rows / sizeof seen_rows[0], 32, EV_TAIL_TEXT, 160},
    {&measure_trouble_entry, "measure.trouble", trouble_rows, sizeof trouble_rows / sizeof trouble_rows[0], 32, EV_TAIL_TEXT, 160},
    {&measure_count_entry, "measure.count", count_rows, sizeof count_rows / sizeof count_rows[0], 32, EV_TAIL_TEXT, 32},
    {&measure_lost_entry, "measure.lost", lost_rows, sizeof lost_rows / sizeof lost_rows[0], 24, EV_TAIL_NONE, 0},
    {&measure_closed_entry, "measure.closed", closed_rows, sizeof closed_rows / sizeof closed_rows[0], 16, EV_TAIL_NONE, 0},
};

static void expect_rows(ctest_t *test, const ev_field *fields, const row_expect *want, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_STR(test, fields[index].name, want[index].name);
        CHECK_EQ_I64(test, fields[index].scalar, want[index].scalar);
        CHECK_EQ_I64(test, fields[index].role, want[index].role);
        CHECK_EQ_U64(test, fields[index].offset, want[index].offset);
        CHECK_EQ_U64(test, fields[index].count, want[index].count);
        CHECK_EQ_I64(test, fields[index].bounded, want[index].bounded);
        CHECK_EQ_I64(test, fields[index].low, want[index].low);
        CHECK_EQ_I64(test, fields[index].high, want[index].high);
    }
}

static void t_the_rows_of_every_entry_equal_the_table(ctest_t *test) {
    for (size_t index = 0; index < sizeof entries / sizeof entries[0]; index++) {
        const entry_expect *want = &entries[index];
        CHECK_EQ_STR(test, want->entry->name, want->name);
        CHECK_EQ_U64(test, want->entry->fixed_bytes, want->fixed_bytes);
        CHECK_EQ_I64(test, want->entry->tail, want->tail);
        CHECK_EQ_U64(test, want->entry->tail_max_bytes, want->tail_most);
        CHECK_EQ_U64(test, want->entry->field_count, want->row_count);
        if (want->entry->field_count == want->row_count) {
            expect_rows(test, want->entry->fields, want->rows, want->row_count);
        }
    }
}

static void t_every_entry_is_external_and_only_recorded(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_U64(test, measure_library.entry_count, sizeof entries / sizeof entries[0]);
    for (size_t index = 0; index < sizeof entries / sizeof entries[0]; index++) {
        const ev_entry *entry = entries[index].entry;
        CHECK_EQ_I64(test, evcat_entry_check(entry, &report), EVCAT_OK);
        CHECK(test, measure_library.entries[index] == entry);
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_RECORDED_ONLY);
    }
}

static void t_every_entry_begins_with_its_source(ctest_t *test) {
    for (size_t index = 0; index < measure_library.entry_count; index++) {
        expect_rows(test, measure_library.entries[index]->fields, source_rows, 1);
    }
}

static void t_a_figure_of_a_machine_has_8_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, measure_machine_entry.tail_record_bytes, 8);
    CHECK_EQ_U64(test, measure_machine_entry.tail_field_count, 1);
    expect_rows(test, measure_machine_entry.tail_fields, figure_rows, 1);
}

static void t_the_codes_are_fixed(ctest_t *test) {
    CHECK_EQ_U64(test, MEASURE_FOLD_ONE * 1000 + MEASURE_FOLD_MEAN * 100 + MEASURE_FOLD_MIN * 10 + MEASURE_FOLD_MAX, 1234);
    CHECK_EQ_U64(test, MEASURE_RECEIVED * 10 + MEASURE_SENT, 12);
    CHECK_EQ_U64(test, MEASURE_ANSWERED * 1000 + MEASURE_FAILED * 100 + MEASURE_UNANSWERED * 10 + MEASURE_NOTHING_SENT, 1234);
    CHECK_EQ_U64(test, MEASURE_BEGINS * 10 + MEASURE_ENDS, 12);
    CHECK_EQ_U64(test, MEASURE_PLATFORM_OTHER + MEASURE_PLATFORM_ANDROID * 10 + MEASURE_PLATFORM_IOS, 12);
    CHECK_EQ_U64(test, MEASURE_PLATFORM_LINUX * 100 + MEASURE_PLATFORM_MACOS * 10 + MEASURE_PLATFORM_WINDOWS, 345);
    CHECK_EQ_U64(test, MEASURE_BROWSER_OTHER + MEASURE_BROWSER_CHROME * 100 + MEASURE_BROWSER_EDGE * 10 + MEASURE_BROWSER_FIREFOX, 123);
    CHECK_EQ_U64(test, MEASURE_BROWSER_SAFARI * 100 + MEASURE_BROWSER_SAMSUNG * 10 + MEASURE_BROWSER_NONE, 456);
    CHECK_EQ_U64(test, MEASURE_VISIBLE * 10 + MEASURE_USED, 12);
    CHECK_EQ_U64(test, MEASURE_TAP_ON_NOTHING * 100 + MEASURE_TAP_BESIDE * 10 + MEASURE_TAP_WITHOUT_REACTION, 123);
    CHECK_EQ_U64(test, MEASURE_TAP_ANSWERED_LATE * 100 + MEASURE_TAP_REPEATED * 10 + MEASURE_TAP_OPENED_AND_CLOSED, 456);
    CHECK_EQ_U64(test, MEASURE_FORM_LEFT, 7);
    CHECK_EQ_U64(test, MEASURE_LOST_BY_SENDER * 100 + MEASURE_LOST_BY_HUB * 10 + MEASURE_LOST_BY_FILE, 123);
}

CTEST_SUITE("measure_rows",
            {"the_rows_of_every_entry_equal_the_table", t_the_rows_of_every_entry_equal_the_table},
            {"every_entry_is_external_and_only_recorded", t_every_entry_is_external_and_only_recorded},
            {"every_entry_begins_with_its_source", t_every_entry_begins_with_its_source},
            {"a_figure_of_a_machine_has_8_bytes", t_a_figure_of_a_machine_has_8_bytes},
            {"the_codes_are_fixed", t_the_codes_are_fixed})
