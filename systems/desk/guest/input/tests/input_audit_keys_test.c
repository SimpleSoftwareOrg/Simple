#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/input/tests/input_bench.h"

typedef struct input_audit_key_case {
    uint16_t key_code;
    uint8_t modifiers;
    uint8_t reserved;
    uint32_t expected_count;
} input_audit_key_case;

typedef struct input_audit_bad_key_case {
    uint16_t key_code;
    uint8_t modifiers;
    uint8_t reserved;
} input_audit_bad_key_case;

static bench_trace audit_trace;
static input_state audit_saved;

static const input_audit_key_case audit_closed_cases[] = {
    {49, 0, 0, 3},
    {50, 0, 0, 3},
    {50, 1, 0, 5},
    {52, 0, 0, 3},
    {51, 0, 0, 3},
    {55, 0, 0, 3},
    {54, 0, 0, 3},
    {48, 0, 0, 3},
};

static const input_audit_bad_key_case audit_chord_cases[] = {
    {23, 2, 0},
    {12, 2, 0},
    {20, 2, 0},
    {9, 3, 0},
    {69, 0, 0},
    {50, 4, 0},
    {61, 4, 0},
    {17, 2, 0},
    {14, 2, 0},
    {18, 2, 0},
    {62, 0, 0},
};

static const input_audit_bad_key_case audit_bad_key_cases[] = {
    {0, 0, 0},
    {70, 0, 0},
    {71, 0, 0},
    {65535, 0, 0},
    {50, 0x10u, 0},
    {1, 0x10u, 0},
};

static const uint16_t audit_unlisted_codes[] = {1, 53, 56, 57};

static void input_audit_keys_expect_accepted(ctest_t *test, uint16_t key_code, uint8_t modifiers,
                                             uint32_t expected_count) {
    memset(&audit_trace, 0, sizeof audit_trace);
    CHECK(test, input_bench_open());
    CHECK_EQ_I64(test, bench_set_seed(19), EVTEST_OK);
    CHECK_EQ_I64(test, bench_key(key_code, modifiers, 0, 0), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_KEY);
    CHECK(test, bench_drain_sent(&audit_trace));
    CHECK_EQ_U64(test, audit_trace.count, expected_count);
    CHECK_EQ_U64(test, bench_state()->active_kind, INPUT_ACTIVE_IDLE);
    CHECK_EQ_U64(test, bench_state()->actions_in_run, 1);
}

static void input_audit_keys_closed_key_name_set_accepted(ctest_t *test) {
    uint32_t count = (uint32_t)(sizeof audit_closed_cases / sizeof audit_closed_cases[0]);
    for (uint32_t index = 0; index < count; index++) {
        input_audit_keys_expect_accepted(test, audit_closed_cases[index].key_code,
                                         audit_closed_cases[index].modifiers,
                                         audit_closed_cases[index].expected_count);
    }
}

static void input_audit_keys_playbook_refused_chords_refused(ctest_t *test) {
    uint32_t count = (uint32_t)(sizeof audit_chord_cases / sizeof audit_chord_cases[0]);
    CHECK(test, input_bench_open());
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    for (uint32_t index = 0; index < count; index++) {
        uint16_t key_code = audit_chord_cases[index].key_code;
        CHECK_EQ_I64(test, bench_key(key_code, audit_chord_cases[index].modifiers, 0, 0), EVTEST_OK);
        CHECK(test, input_audit_single_refused(2, key_code));
        CHECK(test, input_audit_state_equals(&audit_saved));
    }
}

static void input_audit_keys_unlisted_names_refused(ctest_t *test) {
    uint32_t count = (uint32_t)(sizeof audit_unlisted_codes / sizeof audit_unlisted_codes[0]);
    CHECK(test, input_bench_open());
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    for (uint32_t index = 0; index < count; index++) {
        uint16_t key_code = audit_unlisted_codes[index];
        CHECK_EQ_I64(test, bench_key(key_code, 0, 0, 0), EVTEST_OK);
        CHECK(test, input_audit_single_refused(3, key_code));
        CHECK(test, input_audit_state_equals(&audit_saved));
    }
}

static void input_audit_keys_bad_key_refused(ctest_t *test) {
    uint32_t count = (uint32_t)(sizeof audit_bad_key_cases / sizeof audit_bad_key_cases[0]);
    CHECK(test, input_bench_open());
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    for (uint32_t index = 0; index < count; index++) {
        uint16_t key_code = audit_bad_key_cases[index].key_code;
        CHECK_EQ_I64(test, bench_key(key_code, audit_bad_key_cases[index].modifiers, 0, 0), EVTEST_OK);
        CHECK(test, input_audit_single_refused(3, key_code));
        CHECK(test, input_audit_state_equals(&audit_saved));
    }
}

CTEST_SUITE("input_audit_keys",
            {"closed_key_name_set_accepted", input_audit_keys_closed_key_name_set_accepted},
            {"playbook_refused_chords_refused", input_audit_keys_playbook_refused_chords_refused},
            {"unlisted_names_refused", input_audit_keys_unlisted_names_refused},
            {"bad_key_refused", input_audit_keys_bad_key_refused})
