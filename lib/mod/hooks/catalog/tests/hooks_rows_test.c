#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"
#include "lib/rt/evcat/evcat.h"

typedef struct hooks_catalog_row_expect_t {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} hooks_catalog_row_expect_t;

static const hooks_catalog_row_expect_t hooks_catalog_received_rows[] = {
    {"blob_hash", EV_U8, EV_PLAIN, 0, 32, false, 0, 0},
    {"arrived_utc", EV_I64, EV_PLAIN, 32, 1, true, 0, 9223372036854775807},
    {"byte_count", EV_U32, EV_PLAIN, 40, 1, true, 0, 1048576},
    {"product", EV_U8, EV_PLAIN, 44, 1, true, 1, 2},
    {"reserved", EV_U8, EV_RESERVED, 45, 3, false, 0, 0},
};

static void hooks_catalog_test_expect_row(ctest_t *test, const ev_field *row,
                                          const hooks_catalog_row_expect_t *want) {
    CHECK_EQ_STR(test, row->name, want->name);
    CHECK_EQ_I64(test, row->scalar, want->scalar);
    CHECK_EQ_I64(test, row->role, want->role);
    CHECK_EQ_U64(test, row->offset, want->offset);
    CHECK_EQ_U64(test, row->count, want->count);
    CHECK_EQ_I64(test, row->bounded, want->bounded);
    CHECK_EQ_I64(test, row->low, want->low);
    CHECK_EQ_I64(test, row->high, want->high);
}

static void hooks_catalog_test_received_rows_equal_struct(ctest_t *test) {
    size_t expected = sizeof hooks_catalog_received_rows / sizeof hooks_catalog_received_rows[0];
    CHECK_EQ_U64(test, hooks_received_entry.field_count, expected);
    for (size_t index = 0; index < expected && index < hooks_received_entry.field_count; index++) {
        hooks_catalog_test_expect_row(test, &hooks_received_entry.fields[index],
                                      &hooks_catalog_received_rows[index]);
    }
}

static void hooks_catalog_test_received_entry_is_external_and_fixed(ctest_t *test) {
    CHECK_EQ_STR(test, hooks_received_entry.name, "hooks.received");
    CHECK_EQ_I64(test, hooks_received_entry.border, EV_EXTERNAL);
    CHECK_EQ_I64(test, hooks_received_entry.use, EV_CONSUMED);
    CHECK_EQ_U64(test, hooks_received_entry.fixed_bytes, 48);
    CHECK_EQ_I64(test, hooks_received_entry.tail, EV_TAIL_NONE);
    CHECK_EQ_U64(test, hooks_received_entry.tail_max_bytes, 0);
    CHECK_EQ_U64(test, hooks_received_entry.tail_record_bytes, 0);
    CHECK(test, hooks_received_entry.tail_fields == NULL);
    CHECK_EQ_U64(test, hooks_received_entry.tail_field_count, 0);
    CHECK_EQ_U64(test, evcat_payload_max(&hooks_received_entry), 48);
}

static void hooks_catalog_test_entry_passes_layout_rules(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_entry_check(&hooks_received_entry, &report), EVCAT_OK);
}

static void hooks_catalog_test_offsets_and_sizes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(hooks_received), 48);
    CHECK_EQ_U64(test, offsetof(hooks_received, blob_hash), 0);
    CHECK_EQ_U64(test, offsetof(hooks_received, arrived_utc), 32);
    CHECK_EQ_U64(test, offsetof(hooks_received, byte_count), 40);
    CHECK_EQ_U64(test, offsetof(hooks_received, product), 44);
    CHECK_EQ_U64(test, offsetof(hooks_received, reserved), 45);
    CHECK_EQ_U64(test, HOOKS_RECEIVED_HASH_BYTES, 32);
    CHECK_EQ_U64(test, HOOKS_RECEIVED_BODY_BYTES_MAX, 1048576);
    CHECK_EQ_U64(test, HOOKS_RECEIVED_PRODUCT_PAGE, 1);
    CHECK_EQ_U64(test, HOOKS_RECEIVED_PRODUCT_INSTAGRAM, 2);
}

CTEST_SUITE("hooks_catalog_rows",
            {"hooks_catalog_received_rows_equal_struct", hooks_catalog_test_received_rows_equal_struct},
            {"hooks_catalog_received_entry_is_external_and_fixed",
             hooks_catalog_test_received_entry_is_external_and_fixed},
            {"hooks_catalog_entry_passes_layout_rules", hooks_catalog_test_entry_passes_layout_rules},
            {"hooks_catalog_offsets_and_sizes_pinned", hooks_catalog_test_offsets_and_sizes_pinned})
