#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/measure/print/rows_least.h"
#include "tools/measure/print/rows_most.h"
#include "tools/measure/print/tests/measureprint_kit.h"

enum { ENTRY_PREFIX = 8, ROWS_LEAST_BYTES = 2088, ROWS_MOST_BYTES = 6349 };

typedef struct rows_case {
    const ev_entry *entry;
    const void *fixed;
} rows_case;

static unsigned char rows_payload[sizeof(measure_machine) + MEASURE_FIGURES_MOST * sizeof(measure_figure)];
static char rows_all[8192];
static size_t rows_all_len;

static const measure_source least_source = {.source = 1, .starts = 1, .label_bytes = 1};
static const measure_machine least_machine = {.source = 1, .fold = 1};
static const measure_step least_step = {.source = 1, .system = 1, .steps = 1};
static const measure_wire least_wire = {.source = 1, .connection = 1, .line = 1, .system = 1, .way = 1};
static const measure_tap least_tap = {
    .source = 1, .press_number = 1, .reacted_us = -1, .sent_us = -1, .answered_us = -1, .drawn_us = -1, .result = 1, .screen_bytes = 1,
};
static const measure_visit least_visit = {.source = 1, .phase = 1};
static const measure_seen least_seen = {.source = 1, .place = 1, .what = 1, .screen_bytes = 1};
static const measure_trouble least_trouble = {.source = 1, .place = 1, .what = 1, .screen_bytes = 1};
static const measure_count least_count = {.source = 1, .name_bytes = 1};
static const measure_lost least_lost = {.source = 1, .stage = 1, .dropped = 1, .total = 1};
static const measure_closed least_closed = {.source = 1};

static const rows_case least_cases[] = {
    {&measure_source_entry, &least_source},
    {&measure_machine_entry, &least_machine},
    {&measure_step_entry, &least_step},
    {&measure_wire_entry, &least_wire},
    {&measure_tap_entry, &least_tap},
    {&measure_visit_entry, &least_visit},
    {&measure_seen_entry, &least_seen},
    {&measure_trouble_entry, &least_trouble},
    {&measure_count_entry, &least_count},
    {&measure_lost_entry, &least_lost},
    {&measure_closed_entry, &least_closed},
};

static const measure_source most_source = {
    .source = UINT32_MAX, .machine = UINT32_MAX, .starts = INT64_MAX, .clock_us = INT64_MAX, .label_bytes = 64,
    .version = {
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    },
};
static const measure_machine most_machine = {
    .source = UINT32_MAX, .span_ms = UINT32_MAX, .known = 9007199254740991, .seen = UINT32_MAX, .fold = 4, .count = MEASURE_FIGURES_MOST,
};
static const measure_step most_step = {
    .source = UINT32_MAX, .system = 16, .kind = UINT16_MAX, .seq = UINT64_MAX, .begin_us = INT64_MAX, .work_us = INT64_MAX,
    .wait_us = INT64_MAX, .longest_us = INT64_MAX, .steps = UINT32_MAX, .records = UINT32_MAX, .refused = UINT32_MAX,
};
static const measure_wire most_wire = {
    .source = UINT32_MAX, .press_number = UINT32_MAX, .press_session = UINT64_MAX, .connection = INT64_MAX, .line = INT64_MAX,
    .at_us = INT64_MAX, .system = 16, .way = 2,
};
static const measure_tap most_tap = {
    .source = UINT32_MAX, .press_number = UINT32_MAX, .press_session = UINT64_MAX, .reacted_us = 600000000, .sent_us = 600000000,
    .answered_us = 600000000, .drawn_us = 600000000, .result = 4, .screen_bytes = 80, .element_bytes = 80,
};
static const measure_visit most_visit = {
    .source = UINT32_MAX, .phase = 2, .role = UINT8_MAX, .platform = 5, .browser = 6, .visit = UINT64_MAX, .mark = UINT64_MAX,
    .length_s = 86400, .browser_version = UINT16_MAX, .width_tens = UINT16_MAX, .height_tens = UINT16_MAX, .brand_bytes = 32,
};
static const measure_seen most_seen = {
    .source = UINT32_MAX, .place = UINT32_MAX, .visit = UINT64_MAX, .what = 2, .screen_bytes = 80, .element_bytes = 80,
};
static const measure_trouble most_trouble = {
    .source = UINT32_MAX, .place = UINT32_MAX, .visit = UINT64_MAX, .what = 7, .screen_bytes = 80, .element_bytes = 80, .touched = UINT8_MAX,
};
static const measure_count most_count = {
    .source = UINT32_MAX, .span_ms = UINT32_MAX, .cases = UINT64_MAX, .total = UINT64_MAX, .name_bytes = 32,
};
static const measure_lost most_lost = {.source = UINT32_MAX, .stage = 3, .dropped = INT64_MAX, .total = INT64_MAX};
static const measure_closed most_closed = {.source = UINT32_MAX, .records = UINT64_MAX};

static const rows_case most_cases[] = {
    {&measure_source_entry, &most_source},
    {&measure_machine_entry, &most_machine},
    {&measure_step_entry, &most_step},
    {&measure_wire_entry, &most_wire},
    {&measure_tap_entry, &most_tap},
    {&measure_visit_entry, &most_visit},
    {&measure_seen_entry, &most_seen},
    {&measure_trouble_entry, &most_trouble},
    {&measure_count_entry, &most_count},
    {&measure_lost_entry, &most_lost},
    {&measure_closed_entry, &most_closed},
};

static uint32_t count_tabs(const char *line, size_t length) {
    uint32_t count = 0;
    for (size_t index = 0; index < length; index++) {
        if (line[index] == '\t') count++;
    }
    return count;
}

static const char *second_line(const char *text) {
    const char *feed = strchr(text, '\n');
    return feed == NULL ? NULL : feed + 1;
}

static void rows_append(const char *text) {
    size_t length = strlen(text);
    if (length <= sizeof rows_all - rows_all_len) memcpy(rows_all + rows_all_len, text, length);
    rows_all_len += length;
    rows_all[rows_all_len < sizeof rows_all ? rows_all_len : sizeof rows_all - 1u] = '\0';
}

static size_t pair_length(const char *text) {
    const char *first = strchr(text, '\n');
    const char *second = first == NULL ? NULL : strchr(first + 1, '\n');
    return second == NULL ? 0 : (size_t)(second - text) + 1u;
}

static void check_rows(ctest_t *test, const rows_case *cases, const char *expected, bool largest) {
    const char *cursor = expected;
    rows_all_len = 0;
    for (size_t index = 0; index < 11u; index++) {
        size_t want_len = pair_length(cursor);
        const char *got;
        measureprint_kit_begin();
        measureprint_kit_time(largest ? INT64_MAX : 0);
        measureprint_kit_add(&measure_source_entry, largest ? UINT64_MAX - 1u : 1u, largest ? (const void *)&most_source : (const void *)&least_source);
        if (cases[index].entry != &measure_source_entry) {
            measureprint_kit_add(cases[index].entry, largest ? UINT64_MAX : 2u, cases[index].fixed);
        }
        measureprint_kit_commit();
        CHECK_EQ_I64(test, measureprint_kit_run(cases[index].entry->name + ENTRY_PREFIX, 0), MEASUREPRINT_GOOD);
        got = measureprint_kit_text();
        CHECK_EQ_U64(test, strlen(got), want_len);
        CHECK(test, strlen(got) == want_len && memcmp(got, cursor, want_len) == 0);
        rows_append(got);
        cursor += want_len;
    }
}

static void t_the_smallest_record_of_each_kind(ctest_t *test) {
    check_rows(test, least_cases, (const char *)measureprint_rows_least, false);
    CHECK_EQ_U64(test, rows_all_len, ROWS_LEAST_BYTES);
    CHECK_EQ_STR(test, rows_all, (const char *)measureprint_rows_least);
}

static void t_the_largest_record_of_each_kind(ctest_t *test) {
    check_rows(test, most_cases, (const char *)measureprint_rows_most, true);
    CHECK_EQ_U64(test, rows_all_len, ROWS_MOST_BYTES);
    CHECK_EQ_STR(test, rows_all, (const char *)measureprint_rows_most);
}

static void t_every_kind_has_its_columns(ctest_t *test) {
    static const uint32_t expected[] = {9, 64, 18, 15, 17, 19, 13, 14, 12, 11, 9};
    const char *cursor = (const char *)measureprint_rows_least;
    for (size_t index = 0; index < sizeof expected / sizeof expected[0]; index++) {
        const char *head_end = strchr(cursor, '\n');
        const char *row_start = head_end + 1;
        const char *row_end = strchr(row_start, '\n');
        CHECK(test, head_end != NULL && row_end != NULL);
        CHECK_EQ_U64(test, count_tabs(cursor, (size_t)(head_end - cursor)) + 1u, expected[index]);
        CHECK_EQ_U64(test, count_tabs(row_start, (size_t)(row_end - row_start)) + 1u, expected[index]);
        cursor = row_end + 1;
    }
}

static uint32_t put_machine(uint64_t known, uint8_t count) {
    measure_machine machine = {.source = 7, .span_ms = 1000, .known = known, .seen = 1, .fold = 1, .count = count};
    int64_t figures[] = {7, 0, 9};
    memcpy(rows_payload, &machine, sizeof machine);
    memcpy(rows_payload + sizeof machine, figures, sizeof figures);
    measureprint_kit_put(MEASUREFILE_SAID, MEASUREFILE_FIRST_KIND + 1u, 2, (ev_bytes){rows_payload, (uint32_t)(sizeof machine + sizeof figures), 0});
    return (uint32_t)(sizeof machine + sizeof figures);
}

static void t_an_unknown_column_is_empty(ctest_t *test) {
    static const char head[] = "5\t1\t2\t0\t3\thub\t\t7\t1000\t1\t1\t7\t\t0";
    char want[128];
    size_t place = sizeof head - 1u;
    const char *row;
    memcpy(want, head, place);
    memset(want + place, '\t', 50);
    place += 50;
    memcpy(want + place, "9\n", 3);
    measureprint_kit_begin();
    measureprint_kit_source(7, 1, core_str_from_cstr("hub"));
    (void)put_machine((UINT64_C(1) << 0) | (UINT64_C(1) << 2) | (UINT64_C(1) << 52), 3);
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("machine", 0), MEASUREPRINT_GOOD);
    row = second_line(measureprint_kit_text());
    CHECK(test, row != NULL);
    CHECK_EQ_STR(test, row, want);
}

static void t_a_mask_that_does_not_fit_its_figures(ctest_t *test) {
    measureprint_kit_begin();
    measureprint_kit_source(7, 1, core_str_from_cstr("hub"));
    (void)put_machine((UINT64_C(1) << 0) | (UINT64_C(1) << 2), 3);
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("machine", 0), MEASUREPRINT_E_DAMAGED);
}

static void t_a_text_makes_no_column_and_no_line(ctest_t *test) {
    static const char label[] = "a\tb\nc\\d\0\xC3";
    measure_step step = {.source = 7, .system = 1, .steps = 1};
    const char *row;
    const char *text;
    measureprint_kit_begin();
    measureprint_kit_source(7, 1, (core_str_t){label, sizeof label - 1u});
    measureprint_kit_add(&measure_step_entry, 2, &step);
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_GOOD);
    text = measureprint_kit_text();
    row = second_line(text);
    CHECK(test, row != NULL && strchr(row, '\n') != NULL && strchr(row, '\n')[1] == '\0');
    CHECK(test, strstr(row, "\ta\\x09b\\x0ac\\\\d\\x00\\xc3\t") != NULL);
    CHECK_EQ_U64(test, count_tabs(text, (size_t)(row - text)), 17);
    CHECK_EQ_U64(test, count_tabs(row, strlen(row)), 17);
}

static void t_a_text_of_a_field_makes_no_column_and_no_line(ctest_t *test) {
    static const char texts[] = "a\tb\\c\nd\\e";
    static const char want[] = "5\t1\t2\t0\t3\thub\t\t7\t1\t0\t-1\t-1\t-1\t-1\t1\ta\\x09b\\\\\tc\\x0ad\\\\e\n";
    measure_tap tap = least_tap;
    const char *row;
    tap.source = 7;
    tap.screen_bytes = 4;
    tap.element_bytes = 5;
    memcpy(rows_payload, &tap, sizeof tap);
    memcpy(rows_payload + sizeof tap, texts, sizeof texts - 1u);
    measureprint_kit_begin();
    measureprint_kit_source(7, 1, core_str_from_cstr("hub"));
    measureprint_kit_put(MEASUREFILE_SAID, MEASUREFILE_FIRST_KIND + 4u, 2, (ev_bytes){rows_payload, (uint32_t)(sizeof tap + sizeof texts - 1u), 0});
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("tap", 0), MEASUREPRINT_GOOD);
    row = second_line(measureprint_kit_text());
    CHECK(test, row != NULL);
    CHECK_EQ_STR(test, row, want);
}

static void t_a_time_that_is_not_known_is_empty(ctest_t *test) {
    measure_step step = {.source = 7, .system = 1, .steps = 1};
    const char *first;
    const char *second;
    measureprint_kit_begin();
    measureprint_kit_source(7, 1, core_str_from_cstr("hub"));
    measureprint_kit_time(INT64_MIN);
    measureprint_kit_add(&measure_step_entry, 2, &step);
    measureprint_kit_time(-1);
    measureprint_kit_add(&measure_step_entry, 3, &step);
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_GOOD);
    first = second_line(measureprint_kit_text());
    second = second_line(first);
    CHECK(test, strncmp(first, "5\t1\t2\t\t3\t", 9) == 0);
    CHECK(test, strncmp(second, "5\t1\t3\t-1\t3\t", 11) == 0);
}

static void t_the_newest_source_counts(ctest_t *test) {
    measure_step step = {.source = 7, .system = 1, .steps = 1};
    const char *first;
    const char *second;
    measureprint_kit_begin();
    measureprint_kit_source(7, 1, core_str_from_cstr("old"));
    measureprint_kit_add(&measure_step_entry, 2, &step);
    measureprint_kit_source(7, 3, core_str_from_cstr("new"));
    measureprint_kit_add(&measure_step_entry, 4, &step);
    measureprint_kit_commit();
    CHECK_EQ_I64(test, measureprint_kit_run("step", 0), MEASUREPRINT_GOOD);
    first = second_line(measureprint_kit_text());
    second = second_line(first);
    CHECK(test, strstr(first, "\told\t") != NULL);
    CHECK(test, strstr(second, "\tnew\t") != NULL);
}

CTEST_SUITE("measureprint_rows",
            {"the_smallest_record_of_each_kind", t_the_smallest_record_of_each_kind},
            {"the_largest_record_of_each_kind", t_the_largest_record_of_each_kind},
            {"every_kind_has_its_columns", t_every_kind_has_its_columns},
            {"an_unknown_column_is_empty", t_an_unknown_column_is_empty},
            {"a_mask_that_does_not_fit_its_figures", t_a_mask_that_does_not_fit_its_figures},
            {"a_text_makes_no_column_and_no_line", t_a_text_makes_no_column_and_no_line},
            {"a_text_of_a_field_makes_no_column_and_no_line", t_a_text_of_a_field_makes_no_column_and_no_line},
            {"a_time_that_is_not_known_is_empty", t_a_time_that_is_not_known_is_empty},
            {"the_newest_source_counts", t_the_newest_source_counts})
