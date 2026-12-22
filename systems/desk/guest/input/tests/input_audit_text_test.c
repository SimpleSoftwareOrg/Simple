#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/input/tests/input_bench.h"

typedef struct input_audit_invalid_case {
    unsigned char bytes[4];
    uint16_t length;
    uint16_t reserved;
} input_audit_invalid_case;

static bench_trace audit_trace;
static input_state audit_saved;
static unsigned char audit_text[2064];

static const input_audit_invalid_case audit_invalid_cases[] = {
    {{0xC0, 0xAF, 0x00, 0x00}, 2, 0},
    {{0xC1, 0xBF, 0x00, 0x00}, 2, 0},
    {{0xC2, 0x20, 0x00, 0x00}, 2, 0},
    {{0xE0, 0x9F, 0xBF, 0x00}, 3, 0},
    {{0xE2, 0x28, 0xA1, 0x00}, 3, 0},
    {{0xED, 0xA0, 0x80, 0x00}, 3, 0},
    {{0xED, 0xBF, 0xBF, 0x00}, 3, 0},
    {{0xE2, 0x82, 0x00, 0x00}, 2, 0},
    {{0xF0, 0x8F, 0xBF, 0xBF}, 4, 0},
    {{0xF0, 0x9F, 0x28, 0x80}, 4, 0},
    {{0xF4, 0x90, 0x80, 0x80}, 4, 0},
    {{0xF0, 0x9F, 0x98, 0x00}, 3, 0},
    {{0xF5, 0x80, 0x80, 0x80}, 4, 0},
};

static void input_audit_text_refused_unchanged(ctest_t *test, uint16_t detail) {
    CHECK(test, input_audit_single_refused(5, detail));
    CHECK(test, input_audit_state_equals(&audit_saved));
}

static void input_audit_text_expect_ascii_key(ctest_t *test, const unsigned char *bytes, uint16_t key_code) {
    guest_input_key item;
    memset(&audit_trace, 0, sizeof audit_trace);
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_type(bytes, 1), EVTEST_OK);
    CHECK(test, bench_drain_sent(&audit_trace));
    CHECK_EQ_U64(test, audit_trace.count, 3);
    CHECK_EQ_U64(test, audit_trace.items[0].kind, GUEST_INPUT_KEY);
    memcpy(&item, audit_trace.items[0].bytes, sizeof item);
    CHECK_EQ_U64(test, item.key_code, key_code);
    CHECK_EQ_U64(test, item.pressed, 1);
}

static void input_audit_text_max_2048_accepted_2049_refused(ctest_t *test) {
    memset(audit_text, 'a', 2049);
    CHECK(test, bench_open());
    CHECK_EQ_U64(test, GUEST_TEXT_MAX, 2048);
    CHECK_EQ_I64(test, bench_type(audit_text, 2048), EVTEST_OK);
    CHECK_EQ_U64(test, bench_out_kind(0), GUEST_INPUT_KEY);
    CHECK_EQ_U64(test, bench_state()->active_kind, INPUT_ACTIVE_TYPE);
    CHECK_EQ_U64(test, bench_state()->text_bytes, 2048);
    CHECK(test, bench_open());
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    CHECK_EQ_I64(test, input_audit_type_raw(audit_text, 2049, 2049), EVTEST_INVALID);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK(test, input_audit_state_equals(&audit_saved));
    CHECK_EQ_I64(test, input_audit_type_raw(audit_text, 2048, 2049), EVTEST_INVALID);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK(test, input_audit_state_equals(&audit_saved));
}

static void input_audit_text_declared_length_mismatch_refused(ctest_t *test) {
    audit_text[0] = (unsigned char)'a';
    CHECK(test, bench_open());
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    CHECK_EQ_I64(test, input_audit_type_raw(audit_text, 0, 1), EVTEST_INVALID);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK(test, input_audit_state_equals(&audit_saved));
    CHECK_EQ_I64(test, input_audit_type_raw(audit_text, 1, 0), EVTEST_INVALID);
    CHECK_EQ_U64(test, bench_outputs(), 0);
    CHECK(test, input_audit_state_equals(&audit_saved));
}

static void input_audit_text_refuses_every_control_byte(ctest_t *test) {
    CHECK(test, bench_open());
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    for (uint32_t value = 0; value < 32; value++) {
        if (value == 9 || value == 10) continue;
        audit_text[0] = (unsigned char)value;
        CHECK_EQ_I64(test, bench_type(audit_text, 1), EVTEST_OK);
        input_audit_text_refused_unchanged(test, 1);
    }
    audit_text[0] = (unsigned char)0x7Fu;
    CHECK_EQ_I64(test, bench_type(audit_text, 1), EVTEST_OK);
    input_audit_text_refused_unchanged(test, 1);
}

static void input_audit_text_refuses_each_invalid_utf8_byte(ctest_t *test) {
    CHECK(test, bench_open());
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    for (uint32_t value = 128; value < 256; value++) {
        audit_text[0] = (unsigned char)value;
        CHECK_EQ_I64(test, bench_type(audit_text, 1), EVTEST_OK);
        input_audit_text_refused_unchanged(test, 1);
    }
}

static void input_audit_text_refuses_invalid_utf8_sequences(ctest_t *test) {
    uint32_t count = (uint32_t)(sizeof audit_invalid_cases / sizeof audit_invalid_cases[0]);
    CHECK(test, bench_open());
    memcpy(&audit_saved, bench_state(), sizeof audit_saved);
    for (uint32_t index = 0; index < count; index++) {
        const unsigned char *bytes = audit_invalid_cases[index].bytes;
        uint16_t length = audit_invalid_cases[index].length;
        CHECK_EQ_I64(test, bench_type(bytes, length), EVTEST_OK);
        input_audit_text_refused_unchanged(test, length);
    }
}

static void input_audit_text_newline_and_tab_accepted(ctest_t *test) {
    const unsigned char newline[] = {'\n'};
    const unsigned char tab[] = {'\t'};
    input_audit_text_expect_ascii_key(test, newline, GUEST_KEY_ENTER);
    input_audit_text_expect_ascii_key(test, tab, GUEST_KEY_TAB);
}

static void input_audit_text_max_codepoint_accepted(ctest_t *test) {
    const unsigned char text[] = {0xF4, 0x8F, 0xBF, 0xBF};
    memset(&audit_trace, 0, sizeof audit_trace);
    CHECK(test, bench_open());
    CHECK_EQ_I64(test, bench_set_seed(31), EVTEST_OK);
    CHECK_EQ_I64(test, bench_type(text, 4), EVTEST_OK);
    CHECK(test, bench_drain_sent(&audit_trace));
    CHECK_EQ_U64(test, audit_trace.count, 21);
    CHECK_EQ_U64(test, audit_trace.items[20].kind, GUEST_INPUT_DONE);
}

CTEST_SUITE("input_audit_text",
            {"max_2048_accepted_2049_refused", input_audit_text_max_2048_accepted_2049_refused},
            {"declared_length_mismatch_refused", input_audit_text_declared_length_mismatch_refused},
            {"refuses_every_control_byte", input_audit_text_refuses_every_control_byte},
            {"refuses_each_invalid_utf8_byte", input_audit_text_refuses_each_invalid_utf8_byte},
            {"refuses_invalid_utf8_sequences", input_audit_text_refuses_invalid_utf8_sequences},
            {"newline_and_tab_accepted", input_audit_text_newline_and_tab_accepted},
            {"max_codepoint_accepted", input_audit_text_max_codepoint_accepted})
