#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/export/catalog/export_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAYLOAD_CAP = 256 };

static unsigned char payload[PAYLOAD_CAP];

static evcat_validity verdict(const ev_entry *entry, uint32_t len) {
    evcat_validity layout = evcat_layout(entry, payload, len);
    return layout != EVCAT_VALID ? layout : evcat_values(entry, payload, len);
}

static void place(const void *fixed, size_t bytes) {
    memset(payload, 'x', sizeof payload);
    memcpy(payload, fixed, bytes);
}

static void t_a_write_has_exactly_its_length(ctest_t *test) {
    export_write fixed = {.starts = 4, .stream = 77, .case_id = 3};
    uint32_t len = 24;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&export_write_entry, len), EVCAT_VALID);
    CHECK(test, verdict(&export_write_entry, len - 1) != EVCAT_VALID);
    CHECK(test, verdict(&export_write_entry, len + 1) != EVCAT_VALID);
}

static void t_a_write_keeps_its_ranges(ctest_t *test) {
    export_write good = {.starts = 4, .stream = 77, .case_id = 3};
    export_write fixed;
    fixed = good;
    fixed.case_id = 0;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&export_write_entry, 24), EVCAT_OUT_OF_RANGE);
}

static void t_a_written_has_exactly_its_length(ctest_t *test) {
    export_written fixed = {.starts = 4, .stream = 77, .bytes = 9, .outcome = EXPORT_OK};
    uint32_t len = 56;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&export_written_entry, len), EVCAT_VALID);
    CHECK(test, verdict(&export_written_entry, len - 1) != EVCAT_VALID);
    CHECK(test, verdict(&export_written_entry, len + 1) != EVCAT_VALID);
    payload[21] = 1;
    CHECK_EQ_I64(test, verdict(&export_written_entry, len), EVCAT_NOT_ZERO);
}

static void t_a_written_keeps_its_ranges(ctest_t *test) {
    export_written good = {.starts = 4, .stream = 77, .bytes = 9, .outcome = EXPORT_OK};
    export_written fixed;
    fixed = good;
    fixed.bytes = 1048577;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&export_written_entry, 56), EVCAT_OUT_OF_RANGE);
    fixed = good;
    fixed.outcome = 6;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&export_written_entry, 56), EVCAT_OUT_OF_RANGE);
}

static void t_a_drop_has_exactly_its_length(ctest_t *test) {
    export_drop fixed = {.starts = 4};
    uint32_t len = 40;
    place(&fixed, sizeof fixed);
    CHECK_EQ_I64(test, verdict(&export_drop_entry, len), EVCAT_VALID);
    CHECK(test, verdict(&export_drop_entry, len - 1) != EVCAT_VALID);
    CHECK(test, verdict(&export_drop_entry, len + 1) != EVCAT_VALID);
}

CTEST_SUITE("export_payload",
            {"a_write_has_exactly_its_length", t_a_write_has_exactly_its_length},
            {"a_write_keeps_its_ranges", t_a_write_keeps_its_ranges},
            {"a_written_has_exactly_its_length", t_a_written_has_exactly_its_length},
            {"a_written_keeps_its_ranges", t_a_written_keeps_its_ranges},
            {"a_drop_has_exactly_its_length", t_a_drop_has_exactly_its_length})
