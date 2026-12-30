#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/press/catalog/press_catalog.h"
#include "lib/mod/press/catalog/press_lock.h"
#include "lib/rt/evcat/evcat.h"

typedef struct press_row_expect {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} press_row_expect;

static const press_row_expect press_asked_rows[] = {
    {"number", EV_U8, EV_PLAIN, 0, 16, false, 0, 0},
    {"shown", EV_U8, EV_PLAIN, 16, 32, false, 0, 0},
    {"conn", EV_U64, EV_PLAIN, 48, 1, false, 0, 0},
    {"starts", EV_U64, EV_PLAIN, 56, 1, true, 1, 1073741823},
    {"page", EV_U64, EV_PLAIN, 64, 1, false, 0, 0},
    {"person", EV_U32, EV_PLAIN, 72, 1, true, 1, 4294967295LL},
    {"project", EV_U32, EV_PLAIN, 76, 1, true, 0, 4294967295LL},
    {"args_bytes", EV_U32, EV_TAIL_PART, 80, 1, true, 0, 65408},
    {"family", EV_U16, EV_PLAIN, 84, 1, true, 1, 1023},
    {"action", EV_U16, EV_PLAIN, 86, 1, true, 1, 1023},
    {"kind", EV_U8, EV_PLAIN, 88, 1, true, 1, 2},
    {"signin", EV_U8, EV_PLAIN, 89, 1, true, 0, 0},
    {"reserved", EV_U8, EV_RESERVED, 90, 2, false, 0, 0},
    {"build", EV_U32, EV_PLAIN, 92, 1, true, 0, 4294967295LL},
};

static const press_row_expect press_answered_rows[] = {
    {"number", EV_U8, EV_PLAIN, 0, 16, false, 0, 0},
    {"conn", EV_U64, EV_PLAIN, 16, 1, false, 0, 0},
    {"outcome", EV_U8, EV_PLAIN, 24, 1, true, 1, 4},
    {"reason", EV_U8, EV_PLAIN, 25, 1, true, 0, 0},
    {"reserved", EV_U8, EV_RESERVED, 26, 6, false, 0, 0},
};

static unsigned char press_payload_buf[65536];

static uint32_t press_build_asked(uint32_t args_bytes) {
    press_asked fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.number[0] = 1;
    fixed.conn = (UINT64_C(1) << 63) | (UINT64_C(3) << 32) | 9u;
    fixed.starts = 3;
    fixed.person = 7;
    fixed.args_bytes = args_bytes;
    fixed.family = 1;
    fixed.action = 1;
    fixed.kind = 1;
    memset(press_payload_buf, 0, sizeof press_payload_buf);
    memcpy(press_payload_buf, &fixed, sizeof fixed);
    memset(press_payload_buf + sizeof fixed, 'a', args_bytes);
    return (uint32_t)sizeof fixed + args_bytes;
}

static void press_expect_rows(ctest_t *test, const ev_entry *entry, const press_row_expect *want, size_t count) {
    CHECK_EQ_U64(test, entry->field_count, count);
    for (size_t index = 0; index < count && index < entry->field_count; index++) {
        const ev_field *row = &entry->fields[index];
        CHECK_EQ_STR(test, row->name, want[index].name);
        CHECK_EQ_I64(test, row->scalar, want[index].scalar);
        CHECK_EQ_I64(test, row->role, want[index].role);
        CHECK_EQ_U64(test, row->offset, want[index].offset);
        CHECK_EQ_U64(test, row->count, want[index].count);
        CHECK_EQ_I64(test, row->bounded, want[index].bounded);
        CHECK_EQ_I64(test, row->low, want[index].low);
        CHECK_EQ_I64(test, row->high, want[index].high);
    }
}

static void t_press_catalog_layout_and_lock(ctest_t *test) {
    evcat_report report;
    evcat_lock_report lock_report;
    CHECK_EQ_I64(test, evcat_check(&press_library, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
    CHECK_EQ_STR(test, press_library.name, "press");
    CHECK_EQ_U64(test, press_library.scope, EV_SCOPE_LIBRARY);
    CHECK_EQ_U64(test, press_library.entry_count, 2);
    CHECK_EQ_I64(test, evcat_lock_check(&press_library, press_lock, press_lock_len, &lock_report), EVCAT_LOCK_OK);
    CHECK_EQ_STR(test, lock_report.expected, "");
}

static void t_press_catalog_fields_match_spec(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(press_asked), 96);
    CHECK_EQ_U64(test, sizeof(press_answered), 32);
    CHECK_EQ_STR(test, press_asked_entry.name, "press.asked");
    CHECK_EQ_U64(test, press_asked_entry.fixed_bytes, 96);
    CHECK_EQ_I64(test, press_asked_entry.tail, EV_TAIL_TEXT);
    CHECK_EQ_U64(test, press_asked_entry.tail_max_bytes, 65408);
    CHECK_EQ_U64(test, 32 + evcat_payload_max(&press_asked_entry), 65536);
    CHECK_EQ_STR(test, press_answered_entry.name, "press.answered");
    CHECK_EQ_U64(test, press_answered_entry.fixed_bytes, 32);
    CHECK_EQ_I64(test, press_answered_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, press_answered_entry.tail_max_bytes, 0);
    press_expect_rows(test, &press_asked_entry, press_asked_rows, sizeof press_asked_rows / sizeof press_asked_rows[0]);
    press_expect_rows(test, &press_answered_entry, press_answered_rows,
                      sizeof press_answered_rows / sizeof press_answered_rows[0]);
}

static void t_press_asked_payload_bounds(ctest_t *test) {
    uint32_t min_len = press_build_asked(0);
    uint32_t max_len;
    CHECK_EQ_I64(test, evcat_layout(&press_asked_entry, press_payload_buf, min_len), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&press_asked_entry, press_payload_buf, min_len), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&press_asked_entry, press_payload_buf, min_len - 1), EVCAT_SHORT);
    max_len = press_build_asked(65408);
    CHECK_EQ_I64(test, evcat_layout(&press_asked_entry, press_payload_buf, max_len), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&press_asked_entry, press_payload_buf, max_len), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&press_asked_entry, press_payload_buf, max_len + 1), EVCAT_LONG);
    press_payload_buf[90] = 1;
    CHECK_EQ_I64(test, evcat_layout(&press_asked_entry, press_payload_buf, max_len), EVCAT_NOT_ZERO);
}

static void t_press_answered_payload_bounds(ctest_t *test) {
    press_answered fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.number[0] = 2;
    fixed.conn = (UINT64_C(1) << 63) | (UINT64_C(1) << 32) | 4u;
    fixed.outcome = 1;
    memcpy(press_payload_buf, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_layout(&press_answered_entry, press_payload_buf, 32), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&press_answered_entry, press_payload_buf, 32), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&press_answered_entry, press_payload_buf, 31), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&press_answered_entry, press_payload_buf, 33), EVCAT_LONG);
    fixed.outcome = 0;
    memcpy(press_payload_buf, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_values(&press_answered_entry, press_payload_buf, 32), EVCAT_OUT_OF_RANGE);
    fixed.outcome = 5;
    memcpy(press_payload_buf, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_values(&press_answered_entry, press_payload_buf, 32), EVCAT_OUT_OF_RANGE);
    fixed.outcome = 4;
    fixed.reason = 1;
    memcpy(press_payload_buf, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_values(&press_answered_entry, press_payload_buf, 32), EVCAT_OUT_OF_RANGE);
    fixed.reason = 0;
    fixed.reserved[5] = 1;
    memcpy(press_payload_buf, &fixed, sizeof fixed);
    CHECK_EQ_I64(test, evcat_layout(&press_answered_entry, press_payload_buf, 32), EVCAT_NOT_ZERO);
}

CTEST_SUITE("press_catalog",
            {"press_catalog_layout_and_lock", t_press_catalog_layout_and_lock},
            {"press_catalog_fields_match_spec", t_press_catalog_fields_match_spec},
            {"press_asked_payload_bounds", t_press_asked_payload_bounds},
            {"press_answered_payload_bounds", t_press_answered_payload_bounds})
