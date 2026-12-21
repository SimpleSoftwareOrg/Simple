#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/ui/catalog/ui_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAYLOAD_CAP = 16448 };

static unsigned char payload[PAYLOAD_CAP];

typedef struct span {
    size_t first;
    size_t count;
} span;

static uint32_t finish(const void *fixed, uint32_t fixed_bytes, uint32_t tail_bytes) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, fixed, fixed_bytes);
    memset(payload + fixed_bytes, 'x', tail_bytes);
    return fixed_bytes + tail_bytes;
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static void expect_fixed_only(ctest_t *test, const ev_entry *entry, uint32_t length, uint32_t bytes) {
    CHECK_EQ_U64(test, length, bytes);
    CHECK_EQ_I64(test, verdict(entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, length - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, length + 1), EVCAT_LONG);
}

static void expect_reserved_zero(ctest_t *test, const ev_entry *entry, uint32_t length, span reserved) {
    for (size_t index = 0; index < reserved.count; index++) {
        payload[reserved.first + index] = 1;
        CHECK_EQ_I64(test, evcat_layout(entry, payload, length), EVCAT_NOT_ZERO);
        payload[reserved.first + index] = 0;
    }
}

static ui_closed closed_fixed(void) {
    ui_closed fixed = {.conn = 4, .sent = UINT64_MAX, .drop_bytes = UI_DROP_MAX, .reason = UI_CLOSED_STALE_TIMEOUT,
                       .skipped = 255};
    return fixed;
}

static void t_opened_is_fixed_and_reserved_is_zero(ctest_t *test) {
    ui_opened fixed = {.conn = 4, .slot = UI_SLOT_LAST};
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_fixed_only(test, &ui_opened_entry, length, UI_OPENED_BYTES);
    expect_reserved_zero(test, &ui_opened_entry, length, (span){9, UI_OPENED_RESERVED_BYTES});
}

static void t_opened_slot_past_the_last_is_out_of_range(ctest_t *test) {
    ui_opened fixed = {.conn = 4, .slot = UI_SLOT_LAST + 1};
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    CHECK_EQ_I64(test, evcat_layout(&ui_opened_entry, payload, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&ui_opened_entry, payload, length), EVCAT_OUT_OF_RANGE);
}

static void t_action_at_one_and_at_the_maximum_is_valid(ctest_t *test) {
    ui_action small = {.conn = 4, .bytes = 1};
    ui_action large = {.conn = 4, .bytes = UI_LINE_MAX};
    uint32_t length = finish(&small, sizeof small, 1);
    CHECK_EQ_I64(test, verdict(&ui_action_entry, length), EVCAT_VALID);
    length = finish(&large, sizeof large, UI_LINE_MAX);
    CHECK_EQ_U64(test, length, UI_ACTION_BYTES + UI_LINE_MAX);
    CHECK_EQ_I64(test, verdict(&ui_action_entry, length), EVCAT_VALID);
}

static void t_action_with_no_bytes_is_out_of_range(ctest_t *test) {
    ui_action fixed = {.conn = 4, .bytes = 0};
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    CHECK_EQ_I64(test, verdict(&ui_action_entry, length), EVCAT_OUT_OF_RANGE);
}

static void t_action_with_a_tail_off_its_part_is_refused(ctest_t *test) {
    ui_action fixed = {.conn = 4, .bytes = 30};
    uint32_t length = finish(&fixed, sizeof fixed, 30);
    CHECK_EQ_I64(test, verdict(&ui_action_entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&ui_action_entry, payload, length + 1), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, evcat_layout(&ui_action_entry, payload, length - 1), EVCAT_TAIL_MISMATCH);
}

static void t_action_reserved_is_zero(ctest_t *test) {
    ui_action fixed = {.conn = 4, .bytes = 1};
    uint32_t length = finish(&fixed, sizeof fixed, 1);
    expect_reserved_zero(test, &ui_action_entry, length, (span){12, 4});
}

static void t_closed_is_fixed_and_reserved_is_zero(ctest_t *test) {
    ui_closed fixed = closed_fixed();
    uint32_t length = finish(&fixed, sizeof fixed, 0);
    expect_fixed_only(test, &ui_closed_entry, length, UI_CLOSED_BYTES);
    expect_reserved_zero(test, &ui_closed_entry, length, (span){22, UI_CLOSED_RESERVED_BYTES});
}

static void t_closed_values_out_of_range_are_refused(ctest_t *test) {
    ui_closed fixed = closed_fixed();
    fixed.reason = 0;
    CHECK_EQ_I64(test, verdict(&ui_closed_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
    fixed.reason = UI_CLOSED_STALE_TIMEOUT + 1;
    CHECK_EQ_I64(test, verdict(&ui_closed_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
    fixed = closed_fixed();
    fixed.drop_bytes = UI_DROP_MAX + 1;
    CHECK_EQ_I64(test, verdict(&ui_closed_entry, finish(&fixed, sizeof fixed, 0)), EVCAT_OUT_OF_RANGE);
}

CTEST_SUITE("ui_payload",
            {"opened_is_fixed_and_reserved_is_zero", t_opened_is_fixed_and_reserved_is_zero},
            {"opened_slot_past_the_last_is_out_of_range", t_opened_slot_past_the_last_is_out_of_range},
            {"action_at_one_and_at_the_maximum_is_valid", t_action_at_one_and_at_the_maximum_is_valid},
            {"action_with_no_bytes_is_out_of_range", t_action_with_no_bytes_is_out_of_range},
            {"action_with_a_tail_off_its_part_is_refused", t_action_with_a_tail_off_its_part_is_refused},
            {"action_reserved_is_zero", t_action_reserved_is_zero},
            {"closed_is_fixed_and_reserved_is_zero", t_closed_is_fixed_and_reserved_is_zero},
            {"closed_values_out_of_range_are_refused", t_closed_values_out_of_range_are_refused})
