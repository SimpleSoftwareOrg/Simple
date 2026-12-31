#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/wsframe/tests/wsframe_kit.h"
#include "lib/fmt/wsframe/wsframe.h"

static uint8_t message_buf[256];
static uint8_t wire_buf[256];
static wsframe_kit_trace trace_buf;

static void check_utf8_single(ctest_t *test, const uint8_t *bytes, size_t len, bool expect_ok) {
    wsframe_reader reader;
    size_t wire_len = wsframe_kit_pack_text(bytes, len, wire_buf, sizeof wire_buf);
    CHECK(test, wire_len > 0u);
    CHECK(test, wsframe_reader_init(&reader, message_buf, sizeof message_buf));
    wsframe_kit_run_step(&reader, (wsframe_bytes){wire_buf, wire_len}, 0u, &trace_buf);
    if (expect_ok) {
        CHECK_EQ_I64(test, trace_buf.last_rc, WSFRAME_READ_NEED_MORE);
        CHECK_EQ_U64(test, trace_buf.event_count, 1u);
        return;
    }
    CHECK_EQ_I64(test, trace_buf.last_rc, WSFRAME_READ_ERROR);
    CHECK_EQ_U64(test, trace_buf.close_code, WSFRAME_CLOSE_BAD_DATA);
}

static void check_utf8_split(ctest_t *test, wsframe_bytes data, size_t cut, bool expect_ok) {
    static const uint8_t ping_bytes[] = {'p', 'i', 'n', 'g'};
    wsframe_reader reader;
    size_t used = 0u;
    wsframe_frame_spec first = {.first_byte = 0x01u, .mask = {1u, 2u, 3u, 4u}, .payload = data.ptr, .len = cut};
    wsframe_frame_spec ping = {.first_byte = 0x89u, .mask = {5u, 6u, 7u, 8u}, .payload = ping_bytes, .len = 4u};
    wsframe_frame_spec second = {.first_byte = 0x80u, .mask = {9u, 10u, 11u, 12u}, .payload = data.ptr + cut, .len = data.len - cut};
    used += wsframe_kit_pack(first, wire_buf + used, sizeof wire_buf - used);
    used += wsframe_kit_pack(ping, wire_buf + used, sizeof wire_buf - used);
    used += wsframe_kit_pack(second, wire_buf + used, sizeof wire_buf - used);
    CHECK(test, wsframe_reader_init(&reader, message_buf, sizeof message_buf));
    wsframe_kit_run_step(&reader, (wsframe_bytes){wire_buf, used}, 1u, &trace_buf);
    if (expect_ok) {
        CHECK_EQ_I64(test, trace_buf.last_rc, WSFRAME_READ_NEED_MORE);
        CHECK_EQ_U64(test, trace_buf.event_count, 2u);
        return;
    }
    CHECK_EQ_I64(test, trace_buf.last_rc, WSFRAME_READ_ERROR);
    CHECK_EQ_U64(test, trace_buf.close_code, WSFRAME_CLOSE_BAD_DATA);
}

static void t_valid_utf8_boundaries(ctest_t *test) {
    static const uint8_t ascii[] = {0x00u, 0x7Fu, 'a'};
    static const uint8_t two_min[] = {0xC2u, 0x80u};
    static const uint8_t two_max[] = {0xDFu, 0xBFu};
    static const uint8_t three_min[] = {0xE0u, 0xA0u, 0x80u};
    static const uint8_t three_before_surrogate[] = {0xEDu, 0x9Fu, 0xBFu};
    static const uint8_t three_after_surrogate[] = {0xEEu, 0x80u, 0x80u};
    static const uint8_t three_max[] = {0xEFu, 0xBFu, 0xBFu};
    static const uint8_t four_min[] = {0xF0u, 0x90u, 0x80u, 0x80u};
    static const uint8_t four_max[] = {0xF4u, 0x8Fu, 0xBFu, 0xBFu};
    check_utf8_single(test, ascii, sizeof ascii, true);
    check_utf8_single(test, two_min, sizeof two_min, true);
    check_utf8_single(test, two_max, sizeof two_max, true);
    check_utf8_single(test, three_min, sizeof three_min, true);
    check_utf8_single(test, three_before_surrogate, sizeof three_before_surrogate, true);
    check_utf8_single(test, three_after_surrogate, sizeof three_after_surrogate, true);
    check_utf8_single(test, three_max, sizeof three_max, true);
    check_utf8_single(test, four_min, sizeof four_min, true);
    check_utf8_single(test, four_max, sizeof four_max, true);
}

static void t_invalid_overlong_and_surrogates(ctest_t *test) {
    static const uint8_t overlong_two[] = {0xC0u, 0xAFu};
    static const uint8_t overlong_c1[] = {0xC1u, 0xBFu};
    static const uint8_t overlong_three_low[] = {0xE0u, 0x80u, 0x80u};
    static const uint8_t overlong_three_high[] = {0xE0u, 0x9Fu, 0xBFu};
    static const uint8_t surrogate_low[] = {0xEDu, 0xA0u, 0x80u};
    static const uint8_t surrogate_high[] = {0xEDu, 0xBFu, 0xBFu};
    static const uint8_t overlong_four_low[] = {0xF0u, 0x80u, 0x80u, 0x80u};
    static const uint8_t overlong_four_high[] = {0xF0u, 0x8Fu, 0xBFu, 0xBFu};
    check_utf8_single(test, overlong_two, sizeof overlong_two, false);
    check_utf8_single(test, overlong_c1, sizeof overlong_c1, false);
    check_utf8_single(test, overlong_three_low, sizeof overlong_three_low, false);
    check_utf8_single(test, overlong_three_high, sizeof overlong_three_high, false);
    check_utf8_single(test, surrogate_low, sizeof surrogate_low, false);
    check_utf8_single(test, surrogate_high, sizeof surrogate_high, false);
    check_utf8_single(test, overlong_four_low, sizeof overlong_four_low, false);
    check_utf8_single(test, overlong_four_high, sizeof overlong_four_high, false);
}

static void t_invalid_range_continuation_and_truncated(ctest_t *test) {
    static const uint8_t above_max[] = {0xF4u, 0x90u, 0x80u, 0x80u};
    static const uint8_t lead_f5[] = {0xF5u, 0x80u, 0x80u, 0x80u};
    static const uint8_t byte_ff[] = {0xFFu};
    static const uint8_t lone_cont[] = {0x80u};
    static const uint8_t trunc_two[] = {0xC3u};
    static const uint8_t trunc_three[] = {0xE2u, 0x82u};
    static const uint8_t trunc_four[] = {0xF0u, 0x9Fu, 0x98u};
    check_utf8_single(test, above_max, sizeof above_max, false);
    check_utf8_single(test, lead_f5, sizeof lead_f5, false);
    check_utf8_single(test, byte_ff, sizeof byte_ff, false);
    check_utf8_single(test, lone_cont, sizeof lone_cont, false);
    check_utf8_single(test, trunc_two, sizeof trunc_two, false);
    check_utf8_single(test, trunc_three, sizeof trunc_three, false);
    check_utf8_single(test, trunc_four, sizeof trunc_four, false);
}

static void t_valid_utf8_split_across_frames_with_ping(ctest_t *test) {
    static const uint8_t euro_and_smile[] = {0xE2u, 0x82u, 0xACu, 0xF0u, 0x9Fu, 0x98u, 0x80u};
    for (size_t cut = 0u; cut <= sizeof euro_and_smile; cut++) {
        check_utf8_split(test, (wsframe_bytes){euro_and_smile, sizeof euro_and_smile}, cut, true);
    }
}

static void t_invalid_utf8_split_across_frames_with_ping(ctest_t *test) {
    static const uint8_t surrogate[] = {'a', 0xEDu, 0xA0u, 0x80u, 'z'};
    static const uint8_t truncated[] = {'a', 0xE2u, 0x82u};
    for (size_t cut = 0u; cut <= sizeof surrogate; cut++) {
        check_utf8_split(test, (wsframe_bytes){surrogate, sizeof surrogate}, cut, false);
    }
    for (size_t cut = 0u; cut <= sizeof truncated; cut++) {
        check_utf8_split(test, (wsframe_bytes){truncated, sizeof truncated}, cut, false);
    }
}

CTEST_SUITE("wsframe_utf8",
            {"valid_utf8_boundaries", t_valid_utf8_boundaries},
            {"invalid_overlong_and_surrogates", t_invalid_overlong_and_surrogates},
            {"invalid_range_continuation_and_truncated", t_invalid_range_continuation_and_truncated},
            {"valid_utf8_split_across_frames_with_ping", t_valid_utf8_split_across_frames_with_ping},
            {"invalid_utf8_split_across_frames_with_ping", t_invalid_utf8_split_across_frames_with_ping})
