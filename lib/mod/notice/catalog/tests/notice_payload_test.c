#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/notice/catalog/notice_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { REPORT_BYTES = 32, ROW_BYTES = 8, ROWS = 240, LAST_ROW = REPORT_BYTES + (ROWS - 1) * ROW_BYTES, ROOM = 2200 };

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

typedef struct part_case {
    const ev_entry *entry;
    uint32_t place;
    uint32_t lowest;
    uint32_t highest;
} part_case;

static unsigned char payload[ROOM];

static const notice_raise least_raise = {.source = 1, .kind = 1, .title_bytes = 1, .source_system = 1};
static const notice_over least_over = {.source = 1, .kind = 1, .source_system = 1, .how = 1};
static const notice_answer least_answer = {.number = 1, .change = 1, .way = 1};
static const notice_later least_later = {.number = 1, .person = 1, .until_s = 1};
static const notice_habits least_habits = {.person = 1};
static const notice_repaired least_repaired = {.kind = 1, .way = 1};
static const notice_kept least_kept = {.number = 1, .since_s = 1, .change = 1, .level = 1, .step = 1,
    .raise = {.source = 1, .kind = 1, .title_bytes = 1, .source_system = 1}};
static const notice_closed least_closed = {.number = 1, .how = 1};
static const notice_refused least_refused = {.request = 1, .reason = 1};
static const notice_answered least_answered = {.number = 1, .source = 1, .kind = 1, .change = 1, .source_system = 1, .way = 1};
static const notice_look least_look = {.number = 1, .person = 1, .sign = 1, .what = 1};
static const notice_handed least_handed = {.number = 1, .kind = 1, .change = 1, .step = 1};
static const notice_mistaken least_mistaken = {.number = 1, .change = 1};
static const notice_send_wanted least_send_wanted = {.message = 1, .person = 1, .count = 1, .level = 1};
static const notice_sent least_sent = {.message = 1, .person = 1, .count = 1, .result = 1};
static const notice_figures least_figures = {.what = 1, .unit = 1};
static const notice_report_made least_report_made = {.person = 1, .until_s = 1, .sort = 1};
static const notice_day_spent least_day_spent = {.person = 1};
static const notice_kind_held least_kind_held = {.kind = 1};
static const notice_report_row least_row = {.entry = 1, .change = 1, .section = 1};

static const least_case least[] = {
    {&notice_raise_entry, &least_raise, 81},
    {&notice_over_entry, &least_over, 32},
    {&notice_answer_entry, &least_answer, 32},
    {&notice_later_entry, &least_later, 16},
    {&notice_habits_entry, &least_habits, 24},
    {&notice_repaired_entry, &least_repaired, 16},
    {&notice_kept_entry, &least_kept, 97},
    {&notice_closed_entry, &least_closed, 24},
    {&notice_refused_entry, &least_refused, 32},
    {&notice_answered_entry, &least_answered, 64},
    {&notice_look_entry, &least_look, 16},
    {&notice_handed_entry, &least_handed, 32},
    {&notice_mistaken_entry, &least_mistaken, 16},
    {&notice_send_wanted_entry, &least_send_wanted, 24},
    {&notice_sent_entry, &least_sent, 24},
    {&notice_figures_entry, &least_figures, 48},
    {&notice_report_made_entry, &least_report_made, 32},
    {&notice_day_spent_entry, &least_day_spent, 24},
    {&notice_kind_held_entry, &least_kind_held, 24},
};

static const field_case field_cases[] = {
    {&notice_raise_entry, 0, 1, 0, UINT8_MAX},
    {&notice_raise_entry, 15, 1, 0, UINT8_MAX},
    {&notice_raise_entry, 16, 8, 1, INT64_MAX},
    {&notice_raise_entry, 24, 8, 0, UINT64_MAX},
    {&notice_raise_entry, 32, 4, 0, UINT32_MAX},
    {&notice_raise_entry, 36, 4, 0, UINT32_MAX},
    {&notice_raise_entry, 40, 4, 0, UINT32_MAX},
    {&notice_raise_entry, 44, 4, 0, UINT32_MAX},
    {&notice_raise_entry, 48, 4, 0, UINT32_MAX},
    {&notice_raise_entry, 52, 4, 0, UINT32_MAX},
    {&notice_raise_entry, 56, 2, 1, UINT16_MAX},
    {&notice_raise_entry, 64, 1, 1, 16},
    {&notice_raise_entry, 65, 1, 0, UINT8_MAX},
    {&notice_raise_entry, 66, 1, 0, 31},
    {&notice_raise_entry, 67, 1, 0, 5},
    {&notice_raise_entry, 68, 1, 0, 5},
    {&notice_raise_entry, 69, 1, 0, 1},
    {&notice_raise_entry, 70, 1, 0, UINT8_MAX},
    {&notice_raise_entry, 71, 1, 0, 2},
    {&notice_raise_entry, 72, 1, 0, UINT8_MAX},
    {&notice_over_entry, 0, 1, 0, UINT8_MAX},
    {&notice_over_entry, 15, 1, 0, UINT8_MAX},
    {&notice_over_entry, 16, 8, 1, INT64_MAX},
    {&notice_over_entry, 24, 4, 0, UINT32_MAX},
    {&notice_over_entry, 28, 2, 1, UINT16_MAX},
    {&notice_over_entry, 30, 1, 1, 16},
    {&notice_over_entry, 31, 1, 1, 3},
    {&notice_answer_entry, 0, 8, 1, UINT32_MAX},
    {&notice_answer_entry, 8, 8, 0, INT64_MAX},
    {&notice_answer_entry, 16, 4, 0, UINT32_MAX},
    {&notice_answer_entry, 20, 2, 1, UINT16_MAX},
    {&notice_answer_entry, 24, 1, 0, 5},
    {&notice_answer_entry, 25, 1, 1, 3},
    {&notice_answer_entry, 26, 1, 0, UINT8_MAX},
    {&notice_later_entry, 0, 8, 1, UINT32_MAX},
    {&notice_later_entry, 8, 4, 1, UINT32_MAX},
    {&notice_later_entry, 12, 4, 1, UINT32_MAX},
    {&notice_habits_entry, 0, 4, 1, UINT32_MAX},
    {&notice_habits_entry, 4, 2, 0, 1439},
    {&notice_habits_entry, 6, 2, 0, 1439},
    {&notice_habits_entry, 8, 2, 0, 1439},
    {&notice_habits_entry, 12, 2, 0, 1439},
    {&notice_habits_entry, 14, 2, 0, 1439},
    {&notice_habits_entry, 16, 1, 0, 1},
    {&notice_repaired_entry, 0, 4, 0, UINT32_MAX},
    {&notice_repaired_entry, 4, 2, 1, UINT16_MAX},
    {&notice_repaired_entry, 6, 1, 1, 3},
    {&notice_repaired_entry, 8, 8, 0, INT64_MAX},
    {&notice_kept_entry, 0, 8, 1, UINT32_MAX},
    {&notice_kept_entry, 8, 4, 1, UINT32_MAX},
    {&notice_kept_entry, 12, 2, 1, UINT16_MAX},
    {&notice_kept_entry, 14, 1, 1, 3},
    {&notice_kept_entry, 15, 1, 1, 4},
    {&notice_kept_entry, 16, 1, 0, UINT8_MAX},
    {&notice_kept_entry, 31, 1, 0, UINT8_MAX},
    {&notice_kept_entry, 32, 8, 1, INT64_MAX},
    {&notice_kept_entry, 40, 8, 0, UINT64_MAX},
    {&notice_kept_entry, 48, 4, 0, UINT32_MAX},
    {&notice_kept_entry, 52, 4, 0, UINT32_MAX},
    {&notice_kept_entry, 56, 4, 0, UINT32_MAX},
    {&notice_kept_entry, 60, 4, 0, UINT32_MAX},
    {&notice_kept_entry, 64, 4, 0, UINT32_MAX},
    {&notice_kept_entry, 68, 4, 0, UINT32_MAX},
    {&notice_kept_entry, 72, 2, 1, UINT16_MAX},
    {&notice_kept_entry, 80, 1, 1, 16},
    {&notice_kept_entry, 81, 1, 0, UINT8_MAX},
    {&notice_kept_entry, 82, 1, 0, 31},
    {&notice_kept_entry, 83, 1, 0, 5},
    {&notice_kept_entry, 84, 1, 0, 5},
    {&notice_kept_entry, 85, 1, 0, 1},
    {&notice_kept_entry, 86, 1, 0, UINT8_MAX},
    {&notice_kept_entry, 87, 1, 0, 2},
    {&notice_kept_entry, 88, 1, 0, UINT8_MAX},
    {&notice_closed_entry, 0, 8, 1, UINT32_MAX},
    {&notice_closed_entry, 8, 8, 0, INT64_MAX},
    {&notice_closed_entry, 16, 4, 0, UINT32_MAX},
    {&notice_closed_entry, 20, 1, 0, 16},
    {&notice_closed_entry, 21, 1, 1, 4},
    {&notice_refused_entry, 0, 1, 0, UINT8_MAX},
    {&notice_refused_entry, 15, 1, 0, UINT8_MAX},
    {&notice_refused_entry, 16, 8, 0, UINT32_MAX},
    {&notice_refused_entry, 24, 2, 0, UINT16_MAX},
    {&notice_refused_entry, 26, 2, 0, UINT16_MAX},
    {&notice_refused_entry, 28, 1, 1, 8},
    {&notice_refused_entry, 29, 1, 1, 16},
    {&notice_answered_entry, 0, 8, 1, UINT32_MAX},
    {&notice_answered_entry, 8, 1, 0, UINT8_MAX},
    {&notice_answered_entry, 23, 1, 0, UINT8_MAX},
    {&notice_answered_entry, 24, 8, 1, INT64_MAX},
    {&notice_answered_entry, 32, 8, 0, UINT64_MAX},
    {&notice_answered_entry, 40, 8, 0, INT64_MAX},
    {&notice_answered_entry, 48, 4, 0, UINT32_MAX},
    {&notice_answered_entry, 52, 2, 1, UINT16_MAX},
    {&notice_answered_entry, 54, 2, 1, UINT16_MAX},
    {&notice_answered_entry, 58, 1, 1, 16},
    {&notice_answered_entry, 59, 1, 0, UINT8_MAX},
    {&notice_answered_entry, 60, 1, 0, 5},
    {&notice_answered_entry, 61, 1, 1, 4},
    {&notice_answered_entry, 62, 1, 0, UINT8_MAX},
    {&notice_look_entry, 0, 8, 1, INT64_MAX},
    {&notice_look_entry, 8, 4, 1, UINT32_MAX},
    {&notice_look_entry, 12, 1, 1, 2},
    {&notice_look_entry, 13, 1, 1, 2},
    {&notice_handed_entry, 0, 8, 1, UINT32_MAX},
    {&notice_handed_entry, 8, 8, 0, UINT64_MAX},
    {&notice_handed_entry, 16, 4, 0, UINT32_MAX},
    {&notice_handed_entry, 20, 2, 1, UINT16_MAX},
    {&notice_handed_entry, 22, 2, 1, UINT16_MAX},
    {&notice_handed_entry, 24, 1, 1, 4},
    {&notice_mistaken_entry, 0, 8, 1, UINT32_MAX},
    {&notice_mistaken_entry, 8, 4, 0, UINT32_MAX},
    {&notice_mistaken_entry, 12, 2, 1, UINT16_MAX},
    {&notice_send_wanted_entry, 0, 8, 1, INT64_MAX},
    {&notice_send_wanted_entry, 8, 4, 1, UINT32_MAX},
    {&notice_send_wanted_entry, 12, 4, 1, UINT32_MAX},
    {&notice_send_wanted_entry, 16, 1, 1, 3},
    {&notice_send_wanted_entry, 17, 1, 0, 1},
    {&notice_sent_entry, 0, 8, 1, INT64_MAX},
    {&notice_sent_entry, 8, 4, 1, UINT32_MAX},
    {&notice_sent_entry, 12, 4, 1, UINT32_MAX},
    {&notice_sent_entry, 16, 1, 1, 3},
    {&notice_figures_entry, 0, 8, 0, UINT64_MAX},
    {&notice_figures_entry, 8, 8, 0, UINT64_MAX},
    {&notice_figures_entry, 16, 8, 0, UINT64_MAX},
    {&notice_figures_entry, 24, 8, 0, UINT64_MAX},
    {&notice_figures_entry, 32, 4, 0, UINT32_MAX},
    {&notice_figures_entry, 36, 2, 0, UINT16_MAX},
    {&notice_figures_entry, 38, 1, 1, 2},
    {&notice_figures_entry, 39, 1, 1, 3},
    {&notice_report_made_entry, 0, 4, 1, UINT32_MAX},
    {&notice_report_made_entry, 4, 4, 0, UINT32_MAX},
    {&notice_report_made_entry, 8, 4, 1, UINT32_MAX},
    {&notice_report_made_entry, 13, 1, 1, 2},
    {&notice_report_made_entry, 16, 2, 0, UINT16_MAX},
    {&notice_report_made_entry, 30, 2, 0, UINT16_MAX},
    {&notice_day_spent_entry, 0, 4, 0, UINT32_MAX},
    {&notice_day_spent_entry, 4, 4, 1, UINT32_MAX},
    {&notice_day_spent_entry, 8, 4, 0, UINT32_MAX},
    {&notice_day_spent_entry, 12, 4, 0, UINT32_MAX},
    {&notice_kind_held_entry, 0, 4, 0, UINT32_MAX},
    {&notice_kind_held_entry, 4, 4, 0, UINT32_MAX},
    {&notice_kind_held_entry, 8, 4, 0, UINT32_MAX},
    {&notice_kind_held_entry, 12, 4, 0, UINT32_MAX},
    {&notice_kind_held_entry, 16, 2, 1, UINT16_MAX},
    {&notice_kind_held_entry, 18, 1, 0, 1},
    {&notice_kind_held_entry, 19, 1, 0, 3},
    {&notice_report_made_entry, LAST_ROW + 0, 4, 1, UINT32_MAX},
    {&notice_report_made_entry, LAST_ROW + 4, 2, 1, UINT16_MAX},
    {&notice_report_made_entry, LAST_ROW + 6, 1, 1, 8},
};

static const spare_case spare_cases[] = {
    {&notice_raise_entry, 73, 3},
    {&notice_raise_entry, 76, 4},
    {&notice_answer_entry, 27, 1},
    {&notice_answer_entry, 28, 4},
    {&notice_habits_entry, 17, 7},
    {&notice_repaired_entry, 7, 1},
    {&notice_kept_entry, 89, 3},
    {&notice_kept_entry, 92, 4},
    {&notice_closed_entry, 22, 2},
    {&notice_refused_entry, 30, 2},
    {&notice_answered_entry, 63, 1},
    {&notice_look_entry, 14, 2},
    {&notice_handed_entry, 25, 7},
    {&notice_mistaken_entry, 14, 2},
    {&notice_send_wanted_entry, 18, 6},
    {&notice_sent_entry, 17, 7},
    {&notice_figures_entry, 40, 8},
    {&notice_report_made_entry, 14, 2},
    {&notice_day_spent_entry, 16, 8},
    {&notice_kind_held_entry, 20, 4},
    {&notice_report_made_entry, LAST_ROW + 7, 1},
};

static const part_case part_cases[] = {
    {&notice_raise_entry, offsetof(notice_raise, title_bytes), 1, 136},
    {&notice_raise_entry, offsetof(notice_raise, words_bytes), 0, 520},
    {&notice_raise_entry, offsetof(notice_raise, choices_bytes), 0, 405},
    {&notice_kept_entry, offsetof(notice_kept, raise.title_bytes), 1, 136},
    {&notice_kept_entry, offsetof(notice_kept, raise.words_bytes), 0, 520},
    {&notice_kept_entry, offsetof(notice_kept, raise.choices_bytes), 0, 405},
    {&notice_answer_entry, offsetof(notice_answer, note_bytes), 0, 2040},
    {&notice_answered_entry, offsetof(notice_answered, note_bytes), 0, 2040},
};

static const size_t least_count = sizeof least / sizeof least[0];
static const size_t field_count = sizeof field_cases / sizeof field_cases[0];
static const size_t spare_count = sizeof spare_cases / sizeof spare_cases[0];
static const size_t part_count = sizeof part_cases / sizeof part_cases[0];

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

static uint32_t build_report(uint32_t count) {
    uint32_t length = build_least(&notice_report_made_entry);
    payload[offsetof(notice_report_made, count)] = (unsigned char)count;
    for (uint32_t row = 0; row < count; row++) {
        memcpy(payload + length, &least_row, sizeof least_row);
        length += ROW_BYTES;
    }
    return length;
}

static uint32_t build(const ev_entry *entry) {
    return entry == &notice_report_made_entry ? build_report(ROWS) : build_least(entry);
}

static void put(uint32_t place, uint32_t width, uint64_t value) {
    for (uint32_t byte = 0; byte < width; byte++) {
        payload[place + byte] = (unsigned char)(value >> 8u * byte & UINT8_MAX);
    }
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    return layout != EVCAT_VALID ? layout : evcat_values(entry, payload, length);
}

static evcat_validity with_value(const field_case *field, uint64_t value) {
    uint32_t length = build(field->entry);
    put(field->place, field->width, value);
    return verdict(field->entry, length);
}

static evcat_validity with_part(const part_case *part, uint32_t bytes) {
    uint32_t length = build_least(part->entry) - part->lowest + bytes;
    put(part->place, sizeof(uint16_t), bytes);
    return verdict(part->entry, length);
}

static void t_the_smallest_record_of_each_entry_is_valid(ctest_t *test) {
    CHECK_EQ_U64(test, least_count, notice_library.entry_count);
    for (size_t index = 0; index < least_count; index++) {
        const ev_entry *entry = least[index].entry;
        CHECK_EQ_I64(test, verdict(entry, build_least(entry)), EVCAT_VALID);
        CHECK_EQ_I64(test, verdict(entry, entry->fixed_bytes - 1u), EVCAT_SHORT);
        CHECK_EQ_I64(test, verdict(entry, evcat_payload_max(entry) + 1u), EVCAT_LONG);
    }
}

static void t_every_field_takes_its_smallest_and_its_largest_value(ctest_t *test) {
    for (size_t index = 0; index < field_count; index++) {
        CHECK_EQ_I64(test, with_value(&field_cases[index], field_cases[index].lowest), EVCAT_VALID);
        CHECK_EQ_I64(test, with_value(&field_cases[index], field_cases[index].highest), EVCAT_VALID);
    }
}

static void t_a_value_beyond_either_border_is_refused(ctest_t *test) {
    for (size_t index = 0; index < field_count; index++) {
        const field_case *field = &field_cases[index];
        uint64_t every_bit = UINT64_MAX >> (64u - 8u * field->width);
        if (field->lowest > 0) CHECK_EQ_I64(test, with_value(field, field->lowest - 1u), EVCAT_OUT_OF_RANGE);
        if (field->highest < every_bit) CHECK_EQ_I64(test, with_value(field, field->highest + 1u), EVCAT_OUT_OF_RANGE);
    }
}

static void t_the_largest_record_of_each_entry_is_valid(ctest_t *test) {
    for (size_t index = 0; index < least_count; index++) {
        const ev_entry *entry = least[index].entry;
        uint32_t length = build(entry);
        for (size_t field = 0; field < field_count; field++) {
            const field_case *most = &field_cases[field];
            if (most->entry == entry) put(most->place, most->width, most->highest);
        }
        for (size_t part = 0; part < part_count; part++) {
            const part_case *text = &part_cases[part];
            if (text->entry != entry) continue;
            put(text->place, sizeof(uint16_t), text->highest);
            length += text->highest - text->lowest;
        }
        CHECK_EQ_I64(test, verdict(entry, length), EVCAT_VALID);
        CHECK(test, verdict(entry, length + 1u) != EVCAT_VALID);
    }
}

static void t_the_tables_name_every_field(ctest_t *test) {
    const size_t both_ends_of_a_list = 7;
    const size_t count_of_the_report = 1;
    size_t fields = notice_report_made_entry.tail_field_count;
    for (size_t index = 0; index < notice_library.entry_count; index++) {
        fields += notice_library.entries[index]->field_count;
    }
    CHECK_EQ_U64(test, field_count - both_ends_of_a_list + spare_count + part_count + count_of_the_report, fields);
}

static void t_spare_bytes_must_be_zero(ctest_t *test) {
    for (size_t index = 0; index < spare_count; index++) {
        const spare_case *spare = &spare_cases[index];
        for (uint32_t byte = 0; byte < spare->count; byte++) {
            uint32_t length = build(spare->entry);
            payload[spare->place + byte] = 1;
            CHECK_EQ_I64(test, verdict(spare->entry, length), EVCAT_OUT_OF_RANGE);
            payload[spare->place + byte] = 128;
            CHECK_EQ_I64(test, verdict(spare->entry, length), EVCAT_OUT_OF_RANGE);
        }
    }
}

static void t_each_text_has_its_smallest_and_largest_length(ctest_t *test) {
    for (size_t index = 0; index < part_count; index++) {
        const part_case *part = &part_cases[index];
        CHECK_EQ_I64(test, with_part(part, part->lowest), EVCAT_VALID);
        CHECK_EQ_I64(test, with_part(part, part->highest), EVCAT_VALID);
        CHECK(test, with_part(part, part->highest + 1u) != EVCAT_VALID);
        if (part->lowest > 0) CHECK_EQ_I64(test, with_part(part, part->lowest - 1u), EVCAT_OUT_OF_RANGE);
    }
}

static void t_a_report_has_as_many_rows_as_it_says(ctest_t *test) {
    CHECK_EQ_I64(test, verdict(&notice_report_made_entry, build_report(0)), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(&notice_report_made_entry, build_report(1)), EVCAT_VALID);
    uint32_t length = build_report(ROWS);
    CHECK_EQ_I64(test, verdict(&notice_report_made_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(&notice_report_made_entry, length - ROW_BYTES), EVCAT_TAIL_MISMATCH);
    payload[offsetof(notice_report_made, count)] = ROWS + 1;
    CHECK_EQ_I64(test, evcat_values(&notice_report_made_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

CTEST_SUITE("notice_payload",
            {"the_smallest_record_of_each_entry_is_valid", t_the_smallest_record_of_each_entry_is_valid},
            {"every_field_takes_its_smallest_and_its_largest_value", t_every_field_takes_its_smallest_and_its_largest_value},
            {"a_value_beyond_either_border_is_refused", t_a_value_beyond_either_border_is_refused},
            {"the_largest_record_of_each_entry_is_valid", t_the_largest_record_of_each_entry_is_valid},
            {"the_tables_name_every_field", t_the_tables_name_every_field},
            {"spare_bytes_must_be_zero", t_spare_bytes_must_be_zero},
            {"each_text_has_its_smallest_and_largest_length", t_each_text_has_its_smallest_and_largest_length},
            {"a_report_has_as_many_rows_as_it_says", t_a_report_has_as_many_rows_as_it_says})
