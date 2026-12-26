#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/stepguard/catalog/stepguard_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct field_expect {
    const char *name;
    ev_scalar scalar;
    uint32_t offset;
    bool bounded;
    int64_t high;
} field_expect;

static const field_expect many_fields[] = {
    {"since_us", EV_I64, 0, false, 0}, {"count", EV_U32, 8, false, 0},      {"reason", EV_U16, 12, false, 0},
    {"module", EV_U16, 14, false, 0},  {"kind", EV_U16, 16, false, 0},      {"emit_kind", EV_U16, 18, false, 0},
    {"of_kind", EV_U32, 20, false, 0}, {"system", EV_U16, 24, true, 16},    {"spare_code", EV_U16, 26, true, 0},
    {"spare", EV_U32, 28, true, 0},
};

static const field_expect quiet_fields[] = {
    {"last_us", EV_I64, 0, false, 0}, {"count", EV_U32, 8, false, 0},
    {"system", EV_U16, 12, true, 16}, {"spare_code", EV_U16, 14, true, 0},
};

static void check_field(ctest_t *test, const ev_field *field, const field_expect *wanted) {
    CHECK_EQ_STR(test, field->name, wanted->name);
    CHECK_EQ_I64(test, field->scalar, wanted->scalar);
    CHECK_EQ_I64(test, field->role, EV_PLAIN);
    CHECK_EQ_U64(test, field->offset, wanted->offset);
    CHECK_EQ_U64(test, field->count, 1);
    CHECK(test, field->bounded == wanted->bounded);
    CHECK_EQ_I64(test, field->low, 0);
    CHECK_EQ_I64(test, field->high, wanted->high);
}

static void check_fields(ctest_t *test, const ev_entry *entry, const field_expect *wanted, size_t count) {
    CHECK_EQ_U64(test, entry->field_count, count);
    CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    CHECK_EQ_I64(test, entry->tail, EV_TAIL_NONE);
    for (size_t index = 0; index < count && index < entry->field_count; index++) {
        check_field(test, &entry->fields[index], &wanted[index]);
    }
}

static void t_the_rows_equal_the_structs(ctest_t *test) {
    CHECK_EQ_U64(test, stepguard_many_entry.fixed_bytes, 32);
    CHECK_EQ_U64(test, stepguard_quiet_entry.fixed_bytes, 16);
    check_fields(test, &stepguard_many_entry, many_fields, sizeof many_fields / sizeof many_fields[0]);
    check_fields(test, &stepguard_quiet_entry, quiet_fields, sizeof quiet_fields / sizeof quiet_fields[0]);
}

static void check_entry(ctest_t *test, const ev_entry *entry, uint32_t system_at) {
    _Alignas(8) unsigned char payload[STEPGUARD_MANY_BYTES + 1];
    uint32_t bytes = entry->fixed_bytes;
    memset(payload, UINT8_MAX, sizeof payload);
    memset(payload + system_at, 0, bytes - system_at);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, bytes), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(entry, payload, bytes), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, bytes - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, bytes + 1), EVCAT_LONG);
    payload[system_at] = STEPGUARD_SYSTEM_MOST;
    CHECK_EQ_I64(test, evcat_values(entry, payload, bytes), EVCAT_VALID);
    payload[system_at]++;
    CHECK_EQ_I64(test, evcat_values(entry, payload, bytes), EVCAT_OUT_OF_RANGE);
    payload[system_at] = 0;
    for (uint32_t position = system_at + 2u; position < bytes; position++) {
        payload[position] = 1;
        CHECK_EQ_I64(test, evcat_layout(entry, payload, bytes), EVCAT_VALID);
        CHECK_EQ_I64(test, evcat_values(entry, payload, bytes), EVCAT_OUT_OF_RANGE);
        payload[position] = 0;
    }
}

static void t_a_system_is_0_to_16_and_spare_bytes_are_0_for_now(ctest_t *test) {
    check_entry(test, &stepguard_many_entry, 24);
    check_entry(test, &stepguard_quiet_entry, 12);
}

CTEST_SUITE("stepguard_payload",
            {"the_rows_equal_the_structs", t_the_rows_equal_the_structs},
            {"a_system_is_0_to_16_and_spare_bytes_are_0_for_now", t_a_system_is_0_to_16_and_spare_bytes_are_0_for_now})
