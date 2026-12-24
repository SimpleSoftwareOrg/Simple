#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/line/catalog/line_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct entry_expect {
    const char *name;
    uint32_t fixed;
    uint32_t most;
} entry_expect;

static const entry_expect wanted[] = {
    {"line.opened", 16, 16}, {"line.in", 24, 24 + 16384}, {"line.out", 24, 24 + 16384},
    {"line.closed", 8, 8},   {"line.taken", 16, 16},      {"line.refused", 16, 16},
};

typedef struct field_expect {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    int64_t low;
    int64_t high;
} field_expect;

static const field_expect opened_fields[] = {
    {"heard", EV_U64, EV_PLAIN, 0, 0, INT64_MAX}, {"connection", EV_U32, EV_PLAIN, 8, 1, 4}, {"spare", EV_U32, EV_PLAIN, 12, 0, 0}};

static const field_expect text_fields[] = {
    {"number", EV_U64, EV_PLAIN, 0, 1, INT64_MAX},    {"connection", EV_U32, EV_PLAIN, 8, 1, 4},
    {"length", EV_U32, EV_TAIL_PART, 12, 0, 16384},   {"form", EV_U8, EV_PLAIN, 16, 0, 0},
    {"spare_byte", EV_U8, EV_PLAIN, 17, 0, 0},        {"spare_code", EV_U16, EV_PLAIN, 18, 0, 0},
    {"spare", EV_U32, EV_PLAIN, 20, 0, 0},
};

static const field_expect closed_fields[] = {
    {"connection", EV_U32, EV_PLAIN, 0, 1, 4}, {"reason", EV_U8, EV_PLAIN, 4, 1, 6},
    {"spare_byte", EV_U8, EV_PLAIN, 5, 0, 0},  {"spare_code", EV_U16, EV_PLAIN, 6, 0, 0},
};

static const field_expect taken_fields[] = {
    {"number", EV_U64, EV_PLAIN, 0, 1, INT64_MAX}, {"connection", EV_U32, EV_PLAIN, 8, 1, 4}, {"spare", EV_U32, EV_PLAIN, 12, 0, 0}};

static const field_expect refused_fields[] = {
    {"number", EV_U64, EV_PLAIN, 0, 1, INT64_MAX}, {"connection", EV_U32, EV_PLAIN, 8, 1, 4},
    {"reason", EV_U8, EV_PLAIN, 12, 1, 2},         {"spare_byte", EV_U8, EV_PLAIN, 13, 0, 0},
    {"spare_code", EV_U16, EV_PLAIN, 14, 0, 0},
};

static void check_fields(ctest_t *test, const ev_entry *entry, const field_expect *rows, size_t count) {
    CHECK_EQ_U64(test, entry->field_count, count);
    for (size_t index = 0; index < count && index < entry->field_count; index++) {
        const ev_field *field = &entry->fields[index];
        CHECK_EQ_STR(test, field->name, rows[index].name);
        CHECK_EQ_I64(test, field->scalar, rows[index].scalar);
        CHECK_EQ_I64(test, field->role, rows[index].role);
        CHECK_EQ_U64(test, field->offset, rows[index].offset);
        CHECK(test, field->bounded && field->count == 1);
        CHECK_EQ_I64(test, field->low, rows[index].low);
        CHECK_EQ_I64(test, field->high, rows[index].high);
    }
}

static void t_every_field_has_its_place_and_range(ctest_t *test) {
    check_fields(test, &line_opened_entry, opened_fields, sizeof opened_fields / sizeof opened_fields[0]);
    check_fields(test, &line_in_entry, text_fields, sizeof text_fields / sizeof text_fields[0]);
    check_fields(test, &line_out_entry, text_fields, sizeof text_fields / sizeof text_fields[0]);
    check_fields(test, &line_closed_entry, closed_fields, sizeof closed_fields / sizeof closed_fields[0]);
    check_fields(test, &line_taken_entry, taken_fields, sizeof taken_fields / sizeof taken_fields[0]);
    check_fields(test, &line_refused_entry, refused_fields, sizeof refused_fields / sizeof refused_fields[0]);
}

static void t_every_entry_is_external_and_consumed(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_U64(test, line_library.entry_count, sizeof wanted / sizeof wanted[0]);
    for (uint16_t index = 0; index < line_library.entry_count; index++) {
        const ev_entry *entry = line_library.entries[index];
        CHECK_EQ_I64(test, evcat_entry_check(entry, &report), EVCAT_OK);
        CHECK_EQ_STR(test, entry->name, wanted[index].name);
        CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
        CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
        CHECK_EQ_U64(test, entry->fixed_bytes, wanted[index].fixed);
        CHECK_EQ_U64(test, evcat_payload_max(entry), wanted[index].most);
    }
}

static void t_reasons_and_limits_keep_their_values(ctest_t *test) {
    CHECK_EQ_I64(test, LINE_CLOSED_GONE, 1);
    CHECK_EQ_I64(test, LINE_CLOSED_STALLED, 2);
    CHECK_EQ_I64(test, LINE_CLOSED_TOO_LONG, 3);
    CHECK_EQ_I64(test, LINE_CLOSED_NOT_UNDERSTOOD, 4);
    CHECK_EQ_I64(test, LINE_CLOSED_COUNT, 5);
    CHECK_EQ_I64(test, LINE_CLOSED_REPLACED, 6);
    CHECK_EQ_I64(test, LINE_REFUSED_FULL, 1);
    CHECK_EQ_I64(test, LINE_REFUSED_NUMBER, 2);
    CHECK_EQ_I64(test, LINE_FORM_PLAIN, 0);
    CHECK_EQ_I64(test, LINE_CONNECTIONS, 4);
    CHECK_EQ_I64(test, LINE_WAITING_MOST, 256);
}

CTEST_SUITE("line_rows",
            {"every_entry_is_external_and_consumed", t_every_entry_is_external_and_consumed},
            {"every_field_has_its_place_and_range", t_every_field_has_its_place_and_range},
            {"reasons_and_limits_keep_their_values", t_reasons_and_limits_keep_their_values})
