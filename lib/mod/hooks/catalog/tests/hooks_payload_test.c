#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"
#include "lib/rt/evcat/evcat.h"

static unsigned char hooks_catalog_payload[HOOKS_RECEIVED_BYTES + 8];

static hooks_received hooks_catalog_payload_good(void) {
    hooks_received record;
    memset(&record, 0, sizeof record);
    memset(record.blob_hash, 0xab, sizeof record.blob_hash);
    record.arrived_utc = 1800000000;
    record.byte_count = 7;
    record.product = HOOKS_RECEIVED_PRODUCT_PAGE;
    return record;
}

static evcat_validity hooks_catalog_payload_verdict(uint32_t length) {
    evcat_validity layout = evcat_layout(&hooks_received_entry, hooks_catalog_payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(&hooks_received_entry, hooks_catalog_payload, length);
}

static void hooks_catalog_payload_place(const hooks_received *record) {
    memset(hooks_catalog_payload, 0x6b, sizeof hooks_catalog_payload);
    memcpy(hooks_catalog_payload, record, sizeof *record);
}

static void hooks_catalog_test_has_exactly_its_size(ctest_t *test) {
    hooks_received fixed = hooks_catalog_payload_good();
    hooks_catalog_payload_place(&fixed);
    CHECK_EQ_I64(test, hooks_catalog_payload_verdict(48), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(&hooks_received_entry, hooks_catalog_payload, 47), EVCAT_SHORT);
    CHECK_EQ_I64(test, evcat_layout(&hooks_received_entry, hooks_catalog_payload, 49), EVCAT_LONG);
}

static void hooks_catalog_test_reserved_bytes_must_be_zero(ctest_t *test) {
    hooks_received fixed = hooks_catalog_payload_good();
    hooks_catalog_payload_place(&fixed);
    for (size_t index = 0; index < sizeof fixed.reserved; index++) {
        hooks_catalog_payload[offsetof(hooks_received, reserved) + index] = 1;
        CHECK_EQ_I64(test, evcat_layout(&hooks_received_entry, hooks_catalog_payload, 48), EVCAT_NOT_ZERO);
        hooks_catalog_payload[offsetof(hooks_received, reserved) + index] = 0;
    }
}

static void hooks_catalog_test_product_is_one_or_two(ctest_t *test) {
    hooks_received fixed = hooks_catalog_payload_good();
    fixed.product = HOOKS_RECEIVED_PRODUCT_PAGE;
    hooks_catalog_payload_place(&fixed);
    CHECK_EQ_I64(test, hooks_catalog_payload_verdict(48), EVCAT_VALID);
    fixed.product = HOOKS_RECEIVED_PRODUCT_INSTAGRAM;
    hooks_catalog_payload_place(&fixed);
    CHECK_EQ_I64(test, hooks_catalog_payload_verdict(48), EVCAT_VALID);
    fixed.product = 0;
    hooks_catalog_payload_place(&fixed);
    CHECK_EQ_I64(test, hooks_catalog_payload_verdict(48), EVCAT_OUT_OF_RANGE);
    fixed.product = 3;
    hooks_catalog_payload_place(&fixed);
    CHECK_EQ_I64(test, hooks_catalog_payload_verdict(48), EVCAT_OUT_OF_RANGE);
}

static void hooks_catalog_test_byte_count_is_bounded(ctest_t *test) {
    hooks_received fixed = hooks_catalog_payload_good();
    fixed.byte_count = 0;
    hooks_catalog_payload_place(&fixed);
    CHECK_EQ_I64(test, hooks_catalog_payload_verdict(48), EVCAT_VALID);
    fixed.byte_count = HOOKS_RECEIVED_BODY_BYTES_MAX;
    hooks_catalog_payload_place(&fixed);
    CHECK_EQ_I64(test, hooks_catalog_payload_verdict(48), EVCAT_VALID);
    fixed.byte_count = HOOKS_RECEIVED_BODY_BYTES_MAX + 1u;
    hooks_catalog_payload_place(&fixed);
    CHECK_EQ_I64(test, hooks_catalog_payload_verdict(48), EVCAT_OUT_OF_RANGE);
}

static void hooks_catalog_test_arrived_utc_is_non_negative(ctest_t *test) {
    hooks_received fixed = hooks_catalog_payload_good();
    fixed.arrived_utc = 0;
    hooks_catalog_payload_place(&fixed);
    CHECK_EQ_I64(test, hooks_catalog_payload_verdict(48), EVCAT_VALID);
    fixed.arrived_utc = 9223372036854775807;
    hooks_catalog_payload_place(&fixed);
    CHECK_EQ_I64(test, hooks_catalog_payload_verdict(48), EVCAT_VALID);
    fixed.arrived_utc = -1;
    hooks_catalog_payload_place(&fixed);
    CHECK_EQ_I64(test, hooks_catalog_payload_verdict(48), EVCAT_OUT_OF_RANGE);
}

static void hooks_catalog_test_hash_takes_any_bytes(ctest_t *test) {
    hooks_received fixed = hooks_catalog_payload_good();
    memset(fixed.blob_hash, 0, sizeof fixed.blob_hash);
    hooks_catalog_payload_place(&fixed);
    CHECK_EQ_I64(test, hooks_catalog_payload_verdict(48), EVCAT_VALID);
    memset(fixed.blob_hash, 0xff, sizeof fixed.blob_hash);
    hooks_catalog_payload_place(&fixed);
    CHECK_EQ_I64(test, hooks_catalog_payload_verdict(48), EVCAT_VALID);
}

CTEST_SUITE("hooks_catalog_payload",
            {"hooks_catalog_has_exactly_its_size", hooks_catalog_test_has_exactly_its_size},
            {"hooks_catalog_reserved_bytes_must_be_zero", hooks_catalog_test_reserved_bytes_must_be_zero},
            {"hooks_catalog_product_is_one_or_two", hooks_catalog_test_product_is_one_or_two},
            {"hooks_catalog_byte_count_is_bounded", hooks_catalog_test_byte_count_is_bounded},
            {"hooks_catalog_arrived_utc_is_non_negative", hooks_catalog_test_arrived_utc_is_non_negative},
            {"hooks_catalog_hash_takes_any_bytes", hooks_catalog_test_hash_takes_any_bytes})
