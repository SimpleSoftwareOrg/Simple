#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/planwork/catalog/planwork_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { DAY_BYTES = 16, ROW_BYTES = 32, ROWS = 10, LAST_ROW = DAY_BYTES + (ROWS - 1) * ROW_BYTES, PIECE_BYTES = 32, NAME_BYTES = 120, ROOM = 400 };

typedef struct least_case {
    const ev_entry *entry;
    const void *fixed;
    uint32_t bytes;
} least_case;

typedef struct field_case {
    const ev_entry *entry;
    uint32_t place;
    uint32_t width;
    uint64_t lowest;
    uint64_t highest;
} field_case;

typedef struct spare_case {
    const ev_entry *entry;
    uint32_t place;
    uint32_t count;
} spare_case;

static const uint64_t NUMBER_MOST = INT64_MAX;

static unsigned char payload[ROOM];

static const planwork_work_asked least_asked = {.own = 1, .wall_limit_ms = 1, .asker = 1, .work_class = 1, .level = 1, .form = 1};
static const planwork_work_answered least_answered = {.own = 1, .asked = 1, .asker = 1, .outcome = 1};
static const planwork_work_withdrawn least_withdrawn = {.own = 1, .asker = 1};
static const planwork_job_shared least_shared = {.own = 1, .item = {.seq = 1, .cluster = 1, .epoch = 1}, .asker = 1};
static const planwork_limits_set least_limits = {.node = 0};
static const planwork_capacity_judged least_capacity = {.dimension = 1, .verdict = 1};
static const planwork_work_used least_used = {.job = 1, .parts = 1};
static const planwork_work_waits least_waits = {.item = {.seq = 1, .cluster = 1, .epoch = 1}, .account_free_at_s = -1, .level = 1};
static const planwork_day_planned least_day = {.count = 0};
static const planwork_day_row least_row = {.item = {.seq = 1, .cluster = 1, .epoch = 1}};
static const planwork_piece_opened least_opened = {.item = {.seq = 1, .cluster = 1, .epoch = 1}, .days = 1, .name_bytes = 1};
static const planwork_piece_used least_piece_used = {.item = {.seq = 1, .cluster = 1, .epoch = 1}};
static const planwork_piece_judged least_judged = {.item = {.seq = 1, .cluster = 1, .epoch = 1}, .verdict = 1, .reason = 1};

static const least_case least[] = {
    {&planwork_work_asked_entry, &least_asked, 120},
    {&planwork_work_answered_entry, &least_answered, 88},
    {&planwork_work_withdrawn_entry, &least_withdrawn, 16},
    {&planwork_job_shared_entry, &least_shared, 32},
    {&planwork_limits_set_entry, &least_limits, 48},
    {&planwork_capacity_judged_entry, &least_capacity, 24},
    {&planwork_work_used_entry, &least_used, 56},
    {&planwork_work_waits_entry, &least_waits, 40},
    {&planwork_day_planned_entry, &least_day, 16},
    {&planwork_piece_opened_entry, &least_opened, 33},
    {&planwork_piece_used_entry, &least_piece_used, 24},
    {&planwork_piece_judged_entry, &least_judged, 24},
};

static const field_case field_cases[] = {
    {&planwork_work_asked_entry, 0, 8, 1, NUMBER_MOST},
    {&planwork_work_asked_entry, 8, 8, 0, NUMBER_MOST},
    {&planwork_work_asked_entry, 16, 8, 0, UINT64_MAX},
    {&planwork_work_asked_entry, 24, 8, 0, UINT64_MAX},
    {&planwork_work_asked_entry, 32, 8, 0, UINT64_MAX},
    {&planwork_work_asked_entry, 40, 8, 0, NUMBER_MOST},
    {&planwork_work_asked_entry, 48, 4, 0, UINT32_MAX},
    {&planwork_work_asked_entry, 52, 4, 0, UINT32_MAX},
    {&planwork_work_asked_entry, 56, 1, 0, UINT8_MAX},
    {&planwork_work_asked_entry, 87, 1, 0, UINT8_MAX},
    {&planwork_work_asked_entry, 88, 4, 0, UINT32_MAX},
    {&planwork_work_asked_entry, 92, 4, 1, 604800000},
    {&planwork_work_asked_entry, 96, 4, 0, UINT32_MAX},
    {&planwork_work_asked_entry, 100, 4, 0, UINT32_MAX},
    {&planwork_work_asked_entry, 104, 4, 0, UINT32_MAX},
    {&planwork_work_asked_entry, 108, 2, 1, 65534},
    {&planwork_work_asked_entry, 110, 1, 1, 2},
    {&planwork_work_asked_entry, 111, 1, 1, 4},
    {&planwork_work_asked_entry, 112, 1, 1, 2},
    {&planwork_work_answered_entry, 0, 8, 1, NUMBER_MOST},
    {&planwork_work_answered_entry, 8, 8, 1, NUMBER_MOST},
    {&planwork_work_answered_entry, 16, 8, 0, NUMBER_MOST},
    {&planwork_work_answered_entry, 24, 8, 0, NUMBER_MOST},
    {&planwork_work_answered_entry, 32, 4, 0, UINT32_MAX},
    {&planwork_work_answered_entry, 36, 4, 0, UINT32_MAX},
    {&planwork_work_answered_entry, 40, 1, 0, UINT8_MAX},
    {&planwork_work_answered_entry, 71, 1, 0, UINT8_MAX},
    {&planwork_work_answered_entry, 72, 4, 0x80000000, 0x7FFFFFFF},
    {&planwork_work_answered_entry, 76, 2, 1, 65534},
    {&planwork_work_answered_entry, 78, 1, 1, 5},
    {&planwork_work_answered_entry, 79, 1, 0, 5},
    {&planwork_work_answered_entry, 80, 1, 0, 7},
    {&planwork_work_answered_entry, 81, 1, 0, UINT8_MAX},
    {&planwork_work_withdrawn_entry, 0, 8, 1, NUMBER_MOST},
    {&planwork_work_withdrawn_entry, 8, 2, 1, 65534},
    {&planwork_job_shared_entry, 0, 8, 1, NUMBER_MOST},
    {&planwork_job_shared_entry, 8, 8, 1, NUMBER_MOST},
    {&planwork_job_shared_entry, 16, 4, 1, UINT32_MAX},
    {&planwork_job_shared_entry, 20, 4, 1, UINT32_MAX},
    {&planwork_job_shared_entry, 24, 2, 1, 65534},
    {&planwork_limits_set_entry, 0, 8, 0, UINT64_MAX},
    {&planwork_limits_set_entry, 8, 8, 0, UINT64_MAX},
    {&planwork_limits_set_entry, 16, 8, 0, UINT64_MAX},
    {&planwork_limits_set_entry, 24, 4, 0, UINT32_MAX},
    {&planwork_limits_set_entry, 28, 4, 0, UINT32_MAX},
    {&planwork_limits_set_entry, 32, 4, 0, UINT32_MAX},
    {&planwork_limits_set_entry, 36, 2, 0, UINT16_MAX},
    {&planwork_limits_set_entry, 38, 1, 0, UINT8_MAX},
    {&planwork_capacity_judged_entry, 0, 4, 0, UINT32_MAX},
    {&planwork_capacity_judged_entry, 4, 4, 0, UINT32_MAX},
    {&planwork_capacity_judged_entry, 8, 4, 0, UINT32_MAX},
    {&planwork_capacity_judged_entry, 12, 4, 0, UINT32_MAX},
    {&planwork_capacity_judged_entry, 16, 2, 0, UINT16_MAX},
    {&planwork_capacity_judged_entry, 18, 1, 1, 5},
    {&planwork_capacity_judged_entry, 19, 1, 1, 3},
    {&planwork_work_used_entry, 0, 8, 1, NUMBER_MOST},
    {&planwork_work_used_entry, 8, 8, 0, NUMBER_MOST},
    {&planwork_work_used_entry, 16, 4, 0, UINT32_MAX},
    {&planwork_work_used_entry, 20, 4, 0, UINT32_MAX},
    {&planwork_work_used_entry, 24, 8, 0, UINT64_MAX},
    {&planwork_work_used_entry, 32, 8, 0, UINT64_MAX},
    {&planwork_work_used_entry, 40, 8, 0, UINT64_MAX},
    {&planwork_work_used_entry, 48, 2, 1, UINT16_MAX},
    {&planwork_work_used_entry, 50, 1, 0, 7},
    {&planwork_work_waits_entry, 0, 8, 1, NUMBER_MOST},
    {&planwork_work_waits_entry, 8, 4, 1, UINT32_MAX},
    {&planwork_work_waits_entry, 12, 4, 1, UINT32_MAX},
    {&planwork_work_waits_entry, 16, 8, UINT64_MAX, NUMBER_MOST},
    {&planwork_work_waits_entry, 24, 4, 0, UINT32_MAX},
    {&planwork_work_waits_entry, 28, 4, 0, UINT32_MAX},
    {&planwork_work_waits_entry, 32, 4, 0, UINT32_MAX},
    {&planwork_work_waits_entry, 36, 1, 1, 4},
    {&planwork_work_waits_entry, 37, 1, 0, 3},
    {&planwork_work_waits_entry, 38, 1, 0, 1},
    {&planwork_day_planned_entry, 0, 4, 0, UINT32_MAX},
    {&planwork_day_planned_entry, LAST_ROW, 8, 1, NUMBER_MOST},
    {&planwork_day_planned_entry, LAST_ROW + 8, 4, 1, UINT32_MAX},
    {&planwork_day_planned_entry, LAST_ROW + 12, 4, 1, UINT32_MAX},
    {&planwork_day_planned_entry, LAST_ROW + 16, 4, 0, UINT32_MAX},
    {&planwork_day_planned_entry, LAST_ROW + 20, 4, 0, UINT32_MAX},
    {&planwork_day_planned_entry, LAST_ROW + 24, 4, 0, UINT32_MAX},
    {&planwork_day_planned_entry, LAST_ROW + 28, 1, 0, 4},
    {&planwork_piece_opened_entry, 0, 8, 1, NUMBER_MOST},
    {&planwork_piece_opened_entry, 8, 4, 1, UINT32_MAX},
    {&planwork_piece_opened_entry, 12, 4, 1, UINT32_MAX},
    {&planwork_piece_opened_entry, 16, 4, 0, UINT32_MAX},
    {&planwork_piece_opened_entry, 20, 2, 1, 366},
    {&planwork_piece_opened_entry, 24, 4, 0, UINT32_MAX},
    {&planwork_piece_used_entry, 0, 8, 1, NUMBER_MOST},
    {&planwork_piece_used_entry, 8, 4, 1, UINT32_MAX},
    {&planwork_piece_used_entry, 12, 4, 1, UINT32_MAX},
    {&planwork_piece_used_entry, 16, 8, 0, NUMBER_MOST},
    {&planwork_piece_judged_entry, 0, 8, 1, NUMBER_MOST},
    {&planwork_piece_judged_entry, 8, 4, 1, UINT32_MAX},
    {&planwork_piece_judged_entry, 12, 4, 1, UINT32_MAX},
    {&planwork_piece_judged_entry, 16, 1, 1, 3},
    {&planwork_piece_judged_entry, 17, 1, 1, 4},
};

static const spare_case spare_cases[] = {
    {&planwork_work_asked_entry, 113, 7},
    {&planwork_work_answered_entry, 82, 6},
    {&planwork_work_withdrawn_entry, 10, 6},
    {&planwork_job_shared_entry, 26, 6},
    {&planwork_limits_set_entry, 39, 9},
    {&planwork_capacity_judged_entry, 20, 4},
    {&planwork_work_used_entry, 51, 5},
    {&planwork_work_waits_entry, 39, 1},
    {&planwork_day_planned_entry, 5, 11},
    {&planwork_day_planned_entry, DAY_BYTES + 29, 3},
    {&planwork_day_planned_entry, LAST_ROW + 29, 3},
    {&planwork_piece_opened_entry, 28, 4},
    {&planwork_piece_judged_entry, 18, 6},
};

static const least_case *least_of(const ev_entry *entry) {
    size_t index = 0;
    while (least[index].entry != entry) {
        index++;
    }
    return &least[index];
}

static uint32_t build_least(const ev_entry *entry) {
    const least_case *smallest = least_of(entry);
    memset(payload, 0, sizeof payload);
    memcpy(payload, smallest->fixed, entry->fixed_bytes);
    return smallest->bytes;
}

static uint32_t build_day(uint32_t count) {
    uint32_t length = build_least(&planwork_day_planned_entry);
    payload[offsetof(planwork_day_planned, count)] = (unsigned char)count;
    for (uint32_t row = 0; row < count; row++) {
        memcpy(payload + length, &least_row, sizeof least_row);
        length += ROW_BYTES;
    }
    return length;
}

static uint32_t build_piece(uint32_t name_bytes) {
    build_least(&planwork_piece_opened_entry);
    payload[offsetof(planwork_piece_opened, name_bytes)] = (unsigned char)name_bytes;
    return PIECE_BYTES + name_bytes;
}

static uint32_t build(const ev_entry *entry) {
    return entry == &planwork_day_planned_entry ? build_day(ROWS) : build_least(entry);
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    return layout != EVCAT_VALID ? layout : evcat_values(entry, payload, length);
}

static evcat_validity with_value(const field_case *field, uint64_t value) {
    uint32_t length = build(field->entry);
    for (uint32_t byte = 0; byte < field->width; byte++) {
        payload[field->place + byte] = (unsigned char)(value >> 8u * byte & UINT8_MAX);
    }
    return verdict(field->entry, length);
}

static bool has_border(const field_case *field) {
    uint64_t every_bit = UINT64_MAX >> (64u - 8u * field->width);
    return ((field->highest + 1u) & every_bit) != field->lowest;
}

static void t_the_smallest_record_of_each_entry_is_valid(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof least / sizeof least[0], planwork_library.entry_count);
    for (size_t index = 0; index < sizeof least / sizeof least[0]; index++) {
        const ev_entry *entry = least[index].entry;
        CHECK_EQ_I64(test, verdict(entry, build_least(entry)), EVCAT_VALID);
        CHECK_EQ_I64(test, verdict(entry, entry->fixed_bytes - 1u), EVCAT_SHORT);
        CHECK_EQ_I64(test, verdict(entry, evcat_payload_max(entry) + 1u), EVCAT_LONG);
    }
}

static void t_every_field_takes_its_smallest_and_its_largest_value(ctest_t *test) {
    for (size_t index = 0; index < sizeof field_cases / sizeof field_cases[0]; index++) {
        CHECK_EQ_I64(test, with_value(&field_cases[index], field_cases[index].lowest), EVCAT_VALID);
        CHECK_EQ_I64(test, with_value(&field_cases[index], field_cases[index].highest), EVCAT_VALID);
    }
}

static void t_a_value_beyond_either_border_is_refused(ctest_t *test) {
    for (size_t index = 0; index < sizeof field_cases / sizeof field_cases[0]; index++) {
        const field_case *field = &field_cases[index];
        if (has_border(field)) {
            CHECK_EQ_I64(test, with_value(field, field->lowest - 1u), EVCAT_OUT_OF_RANGE);
            CHECK_EQ_I64(test, with_value(field, field->highest + 1u), EVCAT_OUT_OF_RANGE);
        }
    }
}

static void t_the_table_and_the_spare_bytes_name_every_field(ctest_t *test) {
    size_t fields = planwork_day_planned_entry.tail_field_count;
    for (size_t index = 0; index < planwork_library.entry_count; index++) {
        fields += planwork_library.entries[index]->field_count;
    }
    const size_t digests_twice = 2;
    const size_t first_row_twice = 1;
    const size_t count_and_name = 2;
    CHECK_EQ_U64(test, sizeof field_cases / sizeof field_cases[0] - digests_twice + sizeof spare_cases / sizeof spare_cases[0] - first_row_twice +
                           count_and_name,
                 fields);
}

static void t_spare_bytes_must_be_zero(ctest_t *test) {
    for (size_t index = 0; index < sizeof spare_cases / sizeof spare_cases[0]; index++) {
        const spare_case *spare = &spare_cases[index];
        for (uint32_t byte = 0; byte < spare->count; byte++) {
            uint32_t length = build(spare->entry);
            payload[spare->place + byte] = 1;
            CHECK_EQ_I64(test, verdict(spare->entry, length), EVCAT_NOT_ZERO);
            payload[spare->place + byte] = 128;
            CHECK_EQ_I64(test, verdict(spare->entry, length), EVCAT_NOT_ZERO);
        }
    }
}

static void t_a_day_has_as_many_rows_as_it_says(ctest_t *test) {
    CHECK_EQ_I64(test, verdict(&planwork_day_planned_entry, build_day(0)), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(&planwork_day_planned_entry, build_day(1)), EVCAT_VALID);
    uint32_t length = build_day(ROWS);
    CHECK_EQ_I64(test, verdict(&planwork_day_planned_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(&planwork_day_planned_entry, length - 1u), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, verdict(&planwork_day_planned_entry, length - ROW_BYTES), EVCAT_TAIL_MISMATCH);
    payload[offsetof(planwork_day_planned, count)] = ROWS + 1;
    CHECK_EQ_I64(test, verdict(&planwork_day_planned_entry, length), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_values(&planwork_day_planned_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_a_piece_has_a_name_of_1_to_120_bytes(ctest_t *test) {
    CHECK_EQ_I64(test, verdict(&planwork_piece_opened_entry, build_piece(0)), EVCAT_OUT_OF_RANGE);
    CHECK_EQ_I64(test, verdict(&planwork_piece_opened_entry, build_piece(1)), EVCAT_VALID);
    uint32_t length = build_piece(NAME_BYTES);
    CHECK_EQ_I64(test, verdict(&planwork_piece_opened_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(&planwork_piece_opened_entry, length - 1u), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, verdict(&planwork_piece_opened_entry, build_piece(NAME_BYTES + 1)), EVCAT_LONG);
    CHECK_EQ_I64(test, evcat_values(&planwork_piece_opened_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

CTEST_SUITE("planwork_payload",
            {"the_smallest_record_of_each_entry_is_valid", t_the_smallest_record_of_each_entry_is_valid},
            {"every_field_takes_its_smallest_and_its_largest_value", t_every_field_takes_its_smallest_and_its_largest_value},
            {"a_value_beyond_either_border_is_refused", t_a_value_beyond_either_border_is_refused},
            {"the_table_and_the_spare_bytes_name_every_field", t_the_table_and_the_spare_bytes_name_every_field},
            {"spare_bytes_must_be_zero", t_spare_bytes_must_be_zero},
            {"a_day_has_as_many_rows_as_it_says", t_a_day_has_as_many_rows_as_it_says},
            {"a_piece_has_a_name_of_1_to_120_bytes", t_a_piece_has_a_name_of_1_to_120_bytes})
