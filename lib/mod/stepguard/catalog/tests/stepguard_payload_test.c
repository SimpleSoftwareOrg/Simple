#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/stepguard/catalog/stepguard_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct field_expect {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
} field_expect;

static const field_expect many_fields[] = {
    {"since_us", EV_I64, EV_PLAIN, 0}, {"count", EV_U32, EV_PLAIN, 8},      {"reason", EV_U16, EV_PLAIN, 12},
    {"module", EV_U16, EV_PLAIN, 14},  {"kind", EV_U16, EV_PLAIN, 16},      {"emit_kind", EV_U16, EV_PLAIN, 18},
    {"reserved", EV_U32, EV_RESERVED, 20},
};

static const field_expect quiet_fields[] = {
    {"last_us", EV_I64, EV_PLAIN, 0}, {"count", EV_U32, EV_PLAIN, 8}, {"reserved", EV_U32, EV_RESERVED, 12}};

static void check_fields(ctest_t *test, const ev_entry *entry, const field_expect *wanted, size_t count) {
    CHECK_EQ_U64(test, entry->field_count, count);
    CHECK_EQ_I64(test, entry->border, EV_EXTERNAL);
    CHECK_EQ_I64(test, entry->use, EV_CONSUMED);
    CHECK_EQ_I64(test, entry->tail, EV_TAIL_NONE);
    for (size_t index = 0; index < count && index < entry->field_count; index++) {
        CHECK_EQ_STR(test, entry->fields[index].name, wanted[index].name);
        CHECK_EQ_I64(test, entry->fields[index].scalar, wanted[index].scalar);
        CHECK_EQ_I64(test, entry->fields[index].role, wanted[index].role);
        CHECK_EQ_U64(test, entry->fields[index].offset, wanted[index].offset);
        CHECK(test, !entry->fields[index].bounded);
    }
}

static void t_the_rows_equal_the_structs(ctest_t *test) {
    check_fields(test, &stepguard_many_entry, many_fields, sizeof many_fields / sizeof many_fields[0]);
    check_fields(test, &stepguard_quiet_entry, quiet_fields, sizeof quiet_fields / sizeof quiet_fields[0]);
}

static void check_entry(ctest_t *test, const ev_entry *entry, uint32_t bytes) {
    _Alignas(8) unsigned char payload[STEPGUARD_MANY_BYTES + 1];
    memset(payload, UINT8_MAX, sizeof payload);
    memset(payload + bytes - sizeof(uint32_t), 0, sizeof(uint32_t));
    CHECK_EQ_I64(test, evcat_layout(entry, payload, bytes), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(entry, payload, bytes), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, bytes - 1), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(entry, payload, bytes + 1), EVCAT_LONG);
    payload[bytes - 1] = 1;
    CHECK_EQ_I64(test, evcat_layout(entry, payload, bytes), EVCAT_NOT_ZERO);
}

static void t_every_value_is_allowed_and_only_the_reserved_word_must_be_zero(ctest_t *test) {
    check_entry(test, &stepguard_many_entry, STEPGUARD_MANY_BYTES);
    check_entry(test, &stepguard_quiet_entry, STEPGUARD_QUIET_BYTES);
}

CTEST_SUITE("stepguard_payload",
            {"the_rows_equal_the_structs", t_the_rows_equal_the_structs},
            {"every_value_is_allowed_and_only_the_reserved_word_must_be_zero",
             t_every_value_is_allowed_and_only_the_reserved_word_must_be_zero})
