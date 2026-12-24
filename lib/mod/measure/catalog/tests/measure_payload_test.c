#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/measure/catalog/measure_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { FIGURES = 53, FIGURE_BYTES = 8, MACHINE_BYTES = 32, FULL_BYTES = MACHINE_BYTES + FIGURES * FIGURE_BYTES };

typedef struct size_case {
    const ev_entry *entry;
    const void *fixed;
} size_case;

typedef struct bad_case {
    const ev_entry *entry;
    size_t place;
    size_t width;
    uint64_t value;
    evcat_validity want;
} bad_case;

static unsigned char payload[FULL_BYTES + 1];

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

static const size_case least[] = {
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
};
static const measure_machine most_machine = {
    .source = UINT32_MAX, .span_ms = UINT32_MAX, .known = 9007199254740991, .seen = UINT32_MAX, .fold = 4, .count = FIGURES,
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

static const size_case most[] = {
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

static const bad_case bad_cases[] = {
    {&measure_source_entry, offsetof(measure_source, source), 4, 0, EVCAT_OUT_OF_RANGE},
    {&measure_source_entry, offsetof(measure_source, starts), 8, 0, EVCAT_OUT_OF_RANGE},
    {&measure_source_entry, offsetof(measure_source, starts), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&measure_source_entry, offsetof(measure_source, clock_us), 8, UINT64_MAX, EVCAT_OUT_OF_RANGE},
    {&measure_source_entry, offsetof(measure_source, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&measure_source_entry, offsetof(measure_source, reserved) + 6, 1, 128, EVCAT_NOT_ZERO},
    {&measure_machine_entry, offsetof(measure_machine, source), 4, 0, EVCAT_OUT_OF_RANGE},
    {&measure_machine_entry, offsetof(measure_machine, known), 8, 9007199254740992, EVCAT_OUT_OF_RANGE},
    {&measure_machine_entry, offsetof(measure_machine, fold), 1, 0, EVCAT_OUT_OF_RANGE},
    {&measure_machine_entry, offsetof(measure_machine, fold), 1, 5, EVCAT_OUT_OF_RANGE},
    {&measure_machine_entry, offsetof(measure_machine, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&measure_machine_entry, offsetof(measure_machine, reserved) + 9, 1, 128, EVCAT_NOT_ZERO},
    {&measure_step_entry, offsetof(measure_step, source), 4, 0, EVCAT_OUT_OF_RANGE},
    {&measure_step_entry, offsetof(measure_step, system), 2, 0, EVCAT_OUT_OF_RANGE},
    {&measure_step_entry, offsetof(measure_step, system), 2, 17, EVCAT_OUT_OF_RANGE},
    {&measure_step_entry, offsetof(measure_step, begin_us), 8, UINT64_MAX, EVCAT_OUT_OF_RANGE},
    {&measure_step_entry, offsetof(measure_step, work_us), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&measure_step_entry, offsetof(measure_step, wait_us), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&measure_step_entry, offsetof(measure_step, longest_us), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&measure_step_entry, offsetof(measure_step, steps), 4, 0, EVCAT_OUT_OF_RANGE},
    {&measure_step_entry, offsetof(measure_step, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&measure_step_entry, offsetof(measure_step, reserved) + 3, 1, 128, EVCAT_NOT_ZERO},
    {&measure_wire_entry, offsetof(measure_wire, source), 4, 0, EVCAT_OUT_OF_RANGE},
    {&measure_wire_entry, offsetof(measure_wire, connection), 8, 0, EVCAT_OUT_OF_RANGE},
    {&measure_wire_entry, offsetof(measure_wire, connection), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&measure_wire_entry, offsetof(measure_wire, line), 8, 0, EVCAT_OUT_OF_RANGE},
    {&measure_wire_entry, offsetof(measure_wire, line), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&measure_wire_entry, offsetof(measure_wire, at_us), 8, UINT64_MAX, EVCAT_OUT_OF_RANGE},
    {&measure_wire_entry, offsetof(measure_wire, system), 2, 0, EVCAT_OUT_OF_RANGE},
    {&measure_wire_entry, offsetof(measure_wire, system), 2, 17, EVCAT_OUT_OF_RANGE},
    {&measure_wire_entry, offsetof(measure_wire, way), 1, 0, EVCAT_OUT_OF_RANGE},
    {&measure_wire_entry, offsetof(measure_wire, way), 1, 3, EVCAT_OUT_OF_RANGE},
    {&measure_wire_entry, offsetof(measure_wire, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&measure_wire_entry, offsetof(measure_wire, reserved) + 12, 1, 128, EVCAT_NOT_ZERO},
    {&measure_tap_entry, offsetof(measure_tap, source), 4, 0, EVCAT_OUT_OF_RANGE},
    {&measure_tap_entry, offsetof(measure_tap, press_number), 4, 0, EVCAT_OUT_OF_RANGE},
    {&measure_tap_entry, offsetof(measure_tap, reacted_us), 8, UINT64_MAX - 1u, EVCAT_OUT_OF_RANGE},
    {&measure_tap_entry, offsetof(measure_tap, reacted_us), 8, 600000001, EVCAT_OUT_OF_RANGE},
    {&measure_tap_entry, offsetof(measure_tap, sent_us), 8, UINT64_MAX - 1u, EVCAT_OUT_OF_RANGE},
    {&measure_tap_entry, offsetof(measure_tap, sent_us), 8, 600000001, EVCAT_OUT_OF_RANGE},
    {&measure_tap_entry, offsetof(measure_tap, answered_us), 8, UINT64_MAX - 1u, EVCAT_OUT_OF_RANGE},
    {&measure_tap_entry, offsetof(measure_tap, answered_us), 8, 600000001, EVCAT_OUT_OF_RANGE},
    {&measure_tap_entry, offsetof(measure_tap, drawn_us), 8, UINT64_MAX - 1u, EVCAT_OUT_OF_RANGE},
    {&measure_tap_entry, offsetof(measure_tap, drawn_us), 8, 600000001, EVCAT_OUT_OF_RANGE},
    {&measure_tap_entry, offsetof(measure_tap, result), 1, 0, EVCAT_OUT_OF_RANGE},
    {&measure_tap_entry, offsetof(measure_tap, result), 1, 5, EVCAT_OUT_OF_RANGE},
    {&measure_tap_entry, offsetof(measure_tap, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&measure_tap_entry, offsetof(measure_tap, reserved) + 20, 1, 128, EVCAT_NOT_ZERO},
    {&measure_visit_entry, offsetof(measure_visit, source), 4, 0, EVCAT_OUT_OF_RANGE},
    {&measure_visit_entry, offsetof(measure_visit, phase), 1, 0, EVCAT_OUT_OF_RANGE},
    {&measure_visit_entry, offsetof(measure_visit, phase), 1, 3, EVCAT_OUT_OF_RANGE},
    {&measure_visit_entry, offsetof(measure_visit, platform), 1, 6, EVCAT_OUT_OF_RANGE},
    {&measure_visit_entry, offsetof(measure_visit, browser), 1, 7, EVCAT_OUT_OF_RANGE},
    {&measure_visit_entry, offsetof(measure_visit, length_s), 4, 86401, EVCAT_OUT_OF_RANGE},
    {&measure_visit_entry, offsetof(measure_visit, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&measure_visit_entry, offsetof(measure_visit, reserved) + 12, 1, 128, EVCAT_NOT_ZERO},
    {&measure_seen_entry, offsetof(measure_seen, source), 4, 0, EVCAT_OUT_OF_RANGE},
    {&measure_seen_entry, offsetof(measure_seen, place), 4, 0, EVCAT_OUT_OF_RANGE},
    {&measure_seen_entry, offsetof(measure_seen, what), 1, 0, EVCAT_OUT_OF_RANGE},
    {&measure_seen_entry, offsetof(measure_seen, what), 1, 3, EVCAT_OUT_OF_RANGE},
    {&measure_seen_entry, offsetof(measure_seen, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&measure_seen_entry, offsetof(measure_seen, reserved) + 12, 1, 128, EVCAT_NOT_ZERO},
    {&measure_trouble_entry, offsetof(measure_trouble, source), 4, 0, EVCAT_OUT_OF_RANGE},
    {&measure_trouble_entry, offsetof(measure_trouble, place), 4, 0, EVCAT_OUT_OF_RANGE},
    {&measure_trouble_entry, offsetof(measure_trouble, what), 1, 0, EVCAT_OUT_OF_RANGE},
    {&measure_trouble_entry, offsetof(measure_trouble, what), 1, 8, EVCAT_OUT_OF_RANGE},
    {&measure_trouble_entry, offsetof(measure_trouble, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&measure_trouble_entry, offsetof(measure_trouble, reserved) + 11, 1, 128, EVCAT_NOT_ZERO},
    {&measure_count_entry, offsetof(measure_count, source), 4, 0, EVCAT_OUT_OF_RANGE},
    {&measure_count_entry, offsetof(measure_count, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&measure_count_entry, offsetof(measure_count, reserved) + 6, 1, 128, EVCAT_NOT_ZERO},
    {&measure_lost_entry, offsetof(measure_lost, source), 4, 0, EVCAT_OUT_OF_RANGE},
    {&measure_lost_entry, offsetof(measure_lost, stage), 1, 0, EVCAT_OUT_OF_RANGE},
    {&measure_lost_entry, offsetof(measure_lost, stage), 1, 4, EVCAT_OUT_OF_RANGE},
    {&measure_lost_entry, offsetof(measure_lost, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&measure_lost_entry, offsetof(measure_lost, reserved) + 2, 1, 128, EVCAT_NOT_ZERO},
    {&measure_lost_entry, offsetof(measure_lost, dropped), 8, 0, EVCAT_OUT_OF_RANGE},
    {&measure_lost_entry, offsetof(measure_lost, dropped), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&measure_lost_entry, offsetof(measure_lost, total), 8, 0, EVCAT_OUT_OF_RANGE},
    {&measure_lost_entry, offsetof(measure_lost, total), 8, (uint64_t)INT64_MAX + 1u, EVCAT_OUT_OF_RANGE},
    {&measure_closed_entry, offsetof(measure_closed, source), 4, 0, EVCAT_OUT_OF_RANGE},
    {&measure_closed_entry, offsetof(measure_closed, reserved), 1, 1, EVCAT_NOT_ZERO},
    {&measure_closed_entry, offsetof(measure_closed, reserved) + 3, 1, 128, EVCAT_NOT_ZERO},
};

static uint32_t text_bytes(const ev_entry *entry) {
    uint32_t length = 0;
    for (size_t index = 0; index < entry->field_count; index++) {
        if (entry->fields[index].role == EV_TAIL_PART) length += payload[entry->fields[index].offset];
    }
    return length;
}

static uint32_t build(const size_case *chosen) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, chosen->fixed, chosen->entry->fixed_bytes);
    if (chosen->entry->tail == EV_TAIL_TEXT) return chosen->entry->fixed_bytes + text_bytes(chosen->entry);
    if (chosen->entry->tail == EV_TAIL_NONE) return chosen->entry->fixed_bytes;
    return MACHINE_BYTES + (uint32_t)payload[offsetof(measure_machine, count)] * FIGURE_BYTES;
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    return layout != EVCAT_VALID ? layout : evcat_values(entry, payload, length);
}

static const size_case *most_of(const ev_entry *entry) {
    size_t index = 0;
    while (most[index].entry != entry) {
        index++;
    }
    return &most[index];
}

static void t_the_smallest_record_of_each_entry_is_valid(ctest_t *test) {
    for (size_t index = 0; index < sizeof least / sizeof least[0]; index++) {
        const ev_entry *entry = least[index].entry;
        CHECK_EQ_I64(test, verdict(entry, build(&least[index])), EVCAT_VALID);
        CHECK_EQ_I64(test, verdict(entry, entry->fixed_bytes - 1u), EVCAT_SHORT);
    }
}

static void t_the_largest_record_of_each_entry_is_valid(ctest_t *test) {
    for (size_t index = 0; index < sizeof most / sizeof most[0]; index++) {
        uint32_t length = build(&most[index]);
        CHECK_EQ_U64(test, length, evcat_payload_max(most[index].entry));
        CHECK_EQ_I64(test, verdict(most[index].entry, length), EVCAT_VALID);
        CHECK_EQ_I64(test, verdict(most[index].entry, length + 1u), EVCAT_LONG);
    }
}

static void t_a_set_reserved_byte_and_a_value_out_of_range_are_refused(ctest_t *test) {
    for (size_t index = 0; index < sizeof bad_cases / sizeof bad_cases[0]; index++) {
        const bad_case *bad = &bad_cases[index];
        uint32_t length = build(most_of(bad->entry));
        for (size_t place = 0; place < bad->width; place++) {
            payload[bad->place + place] = (unsigned char)(bad->value >> 8u * place & UINT8_MAX);
        }
        CHECK_EQ_I64(test, verdict(bad->entry, length), bad->want);
    }
}

static void expect_text_lengths(ctest_t *test, const size_case *largest, const ev_field *part) {
    uint32_t length = build(largest);
    payload[part->offset] = (unsigned char)(part->high + 1);
    CHECK_EQ_I64(test, evcat_values(largest->entry, payload, length), EVCAT_OUT_OF_RANGE);
    payload[part->offset] = (unsigned char)(part->high - 1);
    CHECK_EQ_I64(test, verdict(largest->entry, length), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, verdict(largest->entry, length - 1u), EVCAT_VALID);
    payload[part->offset] = 0;
    CHECK_EQ_I64(test, verdict(largest->entry, length - (uint32_t)part->high), part->low == 0 ? EVCAT_VALID : EVCAT_OUT_OF_RANGE);
}

static void t_each_text_has_a_least_and_a_greatest_length(ctest_t *test) {
    size_t texts = 0;
    for (size_t index = 0; index < sizeof most / sizeof most[0]; index++) {
        const ev_entry *entry = most[index].entry;
        for (size_t place = 0; place < entry->field_count; place++) {
            if (entry->fields[place].role != EV_TAIL_PART) continue;
            expect_text_lengths(test, &most[index], &entry->fields[place]);
            texts++;
        }
    }
    CHECK_EQ_U64(test, texts, 9);
}

CTEST_SUITE("measure_payload",
            {"the_smallest_record_of_each_entry_is_valid", t_the_smallest_record_of_each_entry_is_valid},
            {"the_largest_record_of_each_entry_is_valid", t_the_largest_record_of_each_entry_is_valid},
            {"a_set_reserved_byte_and_a_value_out_of_range_are_refused", t_a_set_reserved_byte_and_a_value_out_of_range_are_refused},
            {"each_text_has_a_least_and_a_greatest_length", t_each_text_has_a_least_and_a_greatest_length})
