#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/input/tests/input_bench.h"

typedef struct input_audit_blob_length_case {
    bool has_hash;
    uint32_t length;
    uint32_t key_events;
    uint16_t expected_detail;
} input_audit_blob_length_case;

typedef struct input_audit_blob_range_case {
    uint32_t offset;
    uint32_t length;
    uint32_t key_events;
    uint16_t expected_detail;
} input_audit_blob_range_case;

typedef struct input_audit_blob_valid_case {
    uint32_t offset;
    uint32_t length;
    uint32_t key_events;
} input_audit_blob_valid_case;

static bench_trace audit_trace;
static input_state audit_saved;

static const input_audit_blob_length_case audit_length_cases[] = {
    {true, 0, 2, 0},
    {true, 1, 2, 1},
    {false, 3, 2, 3},
    {true, 8193, 2, 8193},
    {true, UINT32_MAX, 2, 65535},
};

static const input_audit_blob_range_case audit_range_cases[] = {
    {8190, 3, 2, 2},
    {UINT32_MAX, 3, 2, 2},
    {0, 3, 0, 0},
    {0, 3, 1, 1},
    {0, 3, 3, 3},
    {0, 3, 6, 6},
    {0, 2, 2, 2},
    {0, 3, UINT32_MAX, 65535},
};

static const input_audit_blob_valid_case audit_valid_cases[] = {
    {0, 3, 2},
    {0, 3, 4},
    {8189, 3, 2},
    {0, 8192, 2},
    {0, 8192, 32760},
};

static guest_input_blob_type_wanted input_audit_blob_base(void) {
    guest_input_blob_type_wanted event = {0};
    event.blob_hash[0] = 1u;
    event.offset = 0;
    event.length = 3;
    event.key_events = 2;
    event.site_id = 7;
    event.field_code = 1;
    return event;
}

static void input_audit_blob_type_valid_emits_keys_and_done(ctest_t *test) {
    guest_input_blob_type_wanted event = input_audit_blob_base();
    guest_input_blob_key key_item;
    memset(&audit_trace, 0, sizeof audit_trace);
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_seed(23), EVTEST_OK);
    CHECK_EQ_I64(test, input_audit_blob_type(&event), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_BLOB_KEY);
    CHECK(test, bench_drain_sent(&audit_trace));
    CHECK_EQ_U64(test, audit_trace.count, 3);
    CHECK_EQ_U64(test, audit_trace.items[0].kind, GUEST_INPUT_BLOB_KEY);
    CHECK_EQ_U64(test, audit_trace.items[1].kind, GUEST_INPUT_BLOB_KEY);
    CHECK_EQ_U64(test, audit_trace.items[2].kind, GUEST_INPUT_DONE);
    memcpy(&key_item, audit_trace.items[0].bytes, sizeof key_item);
    CHECK_EQ_U64(test, key_item.offset, 0);
    CHECK_EQ_U64(test, key_item.length, 3);
    CHECK_EQ_U64(test, key_item.key_index, 0);
    CHECK(test, key_item.delay_us >= 20000u && key_item.delay_us <= 85000u);
    memcpy(&key_item, audit_trace.items[1].bytes, sizeof key_item);
    CHECK_EQ_U64(test, key_item.key_index, 1);
    CHECK_EQ_U64(test, bench_state()->active_kind, INPUT_ACTIVE_IDLE);
}

static void input_audit_blob_type_boundaries_accepted(ctest_t *test) {
    uint32_t count = (uint32_t)(sizeof audit_valid_cases / sizeof audit_valid_cases[0]);
    CHECK_EQ_U64(test, GUEST_BLOB_TEXT_MAX, 8192);
    for (uint32_t index = 0; index < count; index++) {
        guest_input_blob_type_wanted event = input_audit_blob_base();
        event.offset = audit_valid_cases[index].offset;
        event.length = audit_valid_cases[index].length;
        event.key_events = audit_valid_cases[index].key_events;
        CHECK(test, input_bench_open());
        CHECK_EQ_I64(test, input_audit_blob_type(&event), EVTEST_OK);
        CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_BLOB_KEY);
    }
}

static void input_audit_blob_type_bad_hash_or_length_refused(ctest_t *test) {
    uint32_t count = (uint32_t)(sizeof audit_length_cases / sizeof audit_length_cases[0]);
    CHECK(test, input_bench_open());
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    for (uint32_t index = 0; index < count; index++) {
        guest_input_blob_type_wanted event = input_audit_blob_base();
        event.blob_hash[0] = audit_length_cases[index].has_hash ? 1u : 0u;
        event.length = audit_length_cases[index].length;
        event.key_events = audit_length_cases[index].key_events;
        CHECK_EQ_I64(test, input_audit_blob_type(&event), EVTEST_OK);
        CHECK(test, input_audit_single_refused(5, audit_length_cases[index].expected_detail));
        CHECK(test, input_audit_state_equals(&audit_saved));
    }
}

static void input_audit_blob_type_bad_range_refused(ctest_t *test) {
    uint32_t count = (uint32_t)(sizeof audit_range_cases / sizeof audit_range_cases[0]);
    CHECK(test, input_bench_open());
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    for (uint32_t index = 0; index < count; index++) {
        guest_input_blob_type_wanted event = input_audit_blob_base();
        event.offset = audit_range_cases[index].offset;
        event.length = audit_range_cases[index].length;
        event.key_events = audit_range_cases[index].key_events;
        CHECK_EQ_I64(test, input_audit_blob_type(&event), EVTEST_OK);
        CHECK(test, input_audit_single_refused(5, audit_range_cases[index].expected_detail));
        CHECK(test, input_audit_state_equals(&audit_saved));
    }
}

CTEST_SUITE("input_audit_blob",
            {"blob_type_valid_emits_keys_and_done", input_audit_blob_type_valid_emits_keys_and_done},
            {"blob_type_boundaries_accepted", input_audit_blob_type_boundaries_accepted},
            {"blob_type_bad_hash_or_length_refused", input_audit_blob_type_bad_hash_or_length_refused},
            {"blob_type_bad_range_refused", input_audit_blob_type_bad_range_refused})
