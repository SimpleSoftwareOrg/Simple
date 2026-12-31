#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/wsframe/tests/wsframe_kit.h"
#include "lib/fmt/wsframe/wsframe.h"

static uint8_t message_buf[256];
static uint8_t binary_wire[300];

static void expect_error(ctest_t *test, const uint8_t *wire, size_t wire_len, uint16_t want_code) {
    wsframe_reader reader;
    wsframe_event event;
    wsframe_bytes input = {wire, wire_len};
    CHECK(test, wsframe_reader_init(&reader, message_buf, sizeof message_buf));
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_ERROR);
    CHECK_EQ_I64(test, event.kind, WSFRAME_EVENT_NONE);
    CHECK_EQ_U64(test, event.close_code, want_code);
}

static void t_unmasked_frames_rejected(ctest_t *test) {
    static const uint8_t rfc_text[] = {0x81u, 0x05u, 'H', 'e', 'l', 'l', 'o'};
    static const uint8_t zero_text[] = {0x81u, 0x00u};
    static const uint8_t rfc_ping[] = {0x89u, 0x05u, 'H', 'e', 'l', 'l', 'o'};
    static const uint8_t unmasked_pong[] = {0x8Au, 0x00u};
    static const uint8_t unmasked_close[] = {0x88u, 0x00u};
    static const uint8_t unmasked_binary[] = {0x82u, 0x00u};
    expect_error(test, rfc_text, sizeof rfc_text, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, zero_text, sizeof zero_text, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, rfc_ping, sizeof rfc_ping, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, unmasked_pong, sizeof unmasked_pong, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, unmasked_close, sizeof unmasked_close, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, unmasked_binary, sizeof unmasked_binary, WSFRAME_CLOSE_PROTOCOL);
}

static void t_reserved_bits_and_unknown_opcodes(ctest_t *test) {
    static const uint8_t rsv_bits[] = {0x10u, 0x20u, 0x40u, 0x70u};
    static const uint8_t bad_ops[] = {3u, 4u, 5u, 6u, 7u, 11u, 12u, 13u, 14u, 15u};
    for (size_t index = 0u; index < sizeof rsv_bits / sizeof rsv_bits[0]; index++) {
        uint8_t frame[] = {(uint8_t)(0x81u | rsv_bits[index]), 0x80u, 0u, 0u, 0u, 0u};
        uint8_t ping[] = {(uint8_t)(0x89u | rsv_bits[index]), 0x80u, 0u, 0u, 0u, 0u};
        expect_error(test, frame, sizeof frame, WSFRAME_CLOSE_PROTOCOL);
        expect_error(test, ping, sizeof ping, WSFRAME_CLOSE_PROTOCOL);
    }
    for (size_t index = 0u; index < sizeof bad_ops / sizeof bad_ops[0]; index++) {
        uint8_t frame[] = {(uint8_t)(0x80u | bad_ops[index]), 0x80u, 0u, 0u, 0u, 0u};
        expect_error(test, frame, sizeof frame, WSFRAME_CLOSE_PROTOCOL);
    }
}

static void t_control_length_and_fragmentation(ctest_t *test) {
    static const uint8_t ping_126[] = {0x89u, 0xFEu, 0x00u, 0x7Eu};
    static const uint8_t pong_127[] = {0x8Au, 0xFFu};
    static const uint8_t close_126[] = {0x88u, 0xFEu, 0x00u, 0x7Eu};
    static const uint8_t ping_frag[] = {0x09u, 0x80u, 0u, 0u, 0u, 0u};
    static const uint8_t pong_frag[] = {0x0Au, 0x80u, 0u, 0u, 0u, 0u};
    static const uint8_t close_frag[] = {0x08u, 0x80u, 0u, 0u, 0u, 0u};
    expect_error(test, ping_126, sizeof ping_126, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, pong_127, sizeof pong_127, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, close_126, sizeof close_126, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, ping_frag, sizeof ping_frag, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, pong_frag, sizeof pong_frag, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, close_frag, sizeof close_frag, WSFRAME_CLOSE_PROTOCOL);
}

static void t_non_minimal_and_msb_lengths(ctest_t *test) {
    static const uint8_t len16_zero[] = {0x81u, 0xFEu, 0x00u, 0x00u, 0u, 0u, 0u, 0u};
    static const uint8_t len16_125[] = {0x81u, 0xFEu, 0x00u, 0x7Du, 0u, 0u, 0u, 0u};
    static const uint8_t len64_zero[] = {0x81u, 0xFFu, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    static const uint8_t len64_125[] = {0x81u, 0xFFu, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 125u};
    static const uint8_t len64_126[] = {0x81u, 0xFFu, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 126u};
    static const uint8_t len64_65535[] = {0x81u, 0xFFu, 0u, 0u, 0u, 0u, 0u, 0u, 0xFFu, 0xFFu};
    static const uint8_t len64_msb[] = {0x81u, 0xFFu, 0x80u, 0u, 0u, 0u, 0u, 0x01u, 0u, 0u};
    expect_error(test, len16_zero, sizeof len16_zero, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, len16_125, sizeof len16_125, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, len64_zero, sizeof len64_zero, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, len64_125, sizeof len64_125, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, len64_126, sizeof len64_126, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, len64_65535, sizeof len64_65535, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, len64_msb, sizeof len64_msb, WSFRAME_CLOSE_PROTOCOL);
}

static void t_continuation_and_interleaved_data(ctest_t *test) {
    static const uint8_t stray_cont[] = {0x80u, 0x80u, 0u, 0u, 0u, 0u};
    static const uint8_t stray_cont_frag[] = {0x00u, 0x80u, 0u, 0u, 0u, 0u};
    static const uint8_t text_in_text[] = {0x01u, 0x81u, 0u, 0u, 0u, 0u, 'a', 0x81u, 0x80u, 0u, 0u, 0u, 0u};
    static const uint8_t bin_in_text[] = {0x01u, 0x81u, 0u, 0u, 0u, 0u, 'a', 0x82u, 0x80u, 0u, 0u, 0u, 0u};
    expect_error(test, stray_cont, sizeof stray_cont, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, stray_cont_frag, sizeof stray_cont_frag, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, text_in_text, sizeof text_in_text, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, bin_in_text, sizeof bin_in_text, WSFRAME_CLOSE_PROTOCOL);
}

static void t_oversize_decided_before_payload(ctest_t *test) {
    static const uint8_t head_126[] = {0x81u, 0xFEu, 0x00u, 0x7Eu};
    static const uint8_t head_65536[] = {0x81u, 0xFFu, 0u, 0u, 0u, 0u, 0u, 0x01u, 0u, 0u};
    static const uint8_t head_huge[] = {0x81u, 0xFFu, 0x7Fu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu};
    static const uint8_t frag_over[] = {0x01u, 0x8Au, 0u, 0u, 0u, 0u, 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 0x80u, 0x86u};
    wsframe_reader reader;
    wsframe_event event;
    wsframe_bytes input = {head_126, sizeof head_126};
    CHECK(test, wsframe_reader_init(&reader, message_buf, 125u));
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_ERROR);
    CHECK_EQ_U64(test, event.close_code, WSFRAME_CLOSE_TOO_BIG);
    input = (wsframe_bytes){head_65536, sizeof head_65536};
    CHECK(test, wsframe_reader_init(&reader, message_buf, sizeof message_buf));
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_ERROR);
    CHECK_EQ_U64(test, event.close_code, WSFRAME_CLOSE_TOO_BIG);
    input = (wsframe_bytes){head_huge, sizeof head_huge};
    CHECK(test, wsframe_reader_init(&reader, message_buf, sizeof message_buf));
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_ERROR);
    CHECK_EQ_U64(test, event.close_code, WSFRAME_CLOSE_TOO_BIG);
    input = (wsframe_bytes){frag_over, sizeof frag_over};
    CHECK(test, wsframe_reader_init(&reader, message_buf, 15u));
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_ERROR);
    CHECK_EQ_U64(test, event.close_code, WSFRAME_CLOSE_TOO_BIG);
}

static void t_binary_and_close_payload_errors(ctest_t *test) {
    static const uint8_t bin_zero[] = {0x82u, 0x80u, 0u, 0u, 0u, 0u};
    static const uint8_t bin_nonmin[] = {0x82u, 0xFEu, 0x00u, 0x05u};
    static const uint8_t close_one[] = {0x88u, 0x81u, 0u, 0u, 0u, 0u, 'x'};
    static const uint8_t close_bad_utf8[] = {0x88u, 0x84u, 0u, 0u, 0u, 0u, 0x03u, 0xE8u, 0xC3u, 0x28u};
    static const uint16_t bad_codes[] = {0u, 999u, 1004u, 1005u, 1006u, 1012u, 1013u, 1014u, 1015u, 1016u, 2999u, 5000u, 65535u};
    uint8_t zeros[256];
    memset(zeros, 0, sizeof zeros);
    wsframe_frame_spec bin_256 = {.first_byte = 0x82u, .mask = {1u, 2u, 3u, 4u}, .payload = zeros, .len = sizeof zeros};
    size_t bin_len = wsframe_kit_pack(bin_256, binary_wire, sizeof binary_wire);
    expect_error(test, bin_zero, sizeof bin_zero, WSFRAME_CLOSE_UNSUPPORTED);
    expect_error(test, binary_wire, bin_len, WSFRAME_CLOSE_UNSUPPORTED);
    expect_error(test, bin_nonmin, sizeof bin_nonmin, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, close_one, sizeof close_one, WSFRAME_CLOSE_PROTOCOL);
    expect_error(test, close_bad_utf8, sizeof close_bad_utf8, WSFRAME_CLOSE_BAD_DATA);
    for (size_t index = 0u; index < sizeof bad_codes / sizeof bad_codes[0]; index++) {
        uint8_t frame[] = {0x88u, 0x82u, 0u, 0u, 0u, 0u, (uint8_t)(bad_codes[index] >> 8u), (uint8_t)(bad_codes[index] & 0xFFu)};
        expect_error(test, frame, sizeof frame, WSFRAME_CLOSE_PROTOCOL);
    }
}

static wsframe_reader api_reader;
static wsframe_reader zeroed_reader;

static void t_api_argument_errors(ctest_t *test) {
    wsframe_event event;
    wsframe_bytes input = {NULL, 0u};
    wsframe_bytes bad_input = {NULL, 3u};
    memset(&zeroed_reader, 0, sizeof zeroed_reader);
    CHECK(test, !wsframe_reader_init(NULL, message_buf, sizeof message_buf));
    CHECK(test, !wsframe_reader_init(&api_reader, NULL, 1u));
    CHECK(test, wsframe_reader_init(&api_reader, message_buf, sizeof message_buf));
    CHECK_EQ_I64(test, wsframe_read(&zeroed_reader, &input, &event), WSFRAME_READ_ERROR);
    CHECK_EQ_U64(test, event.close_code, WSFRAME_CLOSE_INTERNAL);
    CHECK_EQ_I64(test, wsframe_read(&api_reader, &bad_input, &event), WSFRAME_READ_ERROR);
    CHECK_EQ_I64(test, wsframe_read(NULL, &input, &event), WSFRAME_READ_ERROR);
    CHECK_EQ_I64(test, wsframe_read(&api_reader, NULL, &event), WSFRAME_READ_ERROR);
    CHECK_EQ_I64(test, wsframe_read(&api_reader, &input, NULL), WSFRAME_READ_ERROR);
}

CTEST_SUITE("wsframe_reject",
            {"unmasked_frames_rejected", t_unmasked_frames_rejected},
            {"reserved_bits_and_unknown_opcodes", t_reserved_bits_and_unknown_opcodes},
            {"control_length_and_fragmentation", t_control_length_and_fragmentation},
            {"non_minimal_and_msb_lengths", t_non_minimal_and_msb_lengths},
            {"continuation_and_interleaved_data", t_continuation_and_interleaved_data},
            {"oversize_decided_before_payload", t_oversize_decided_before_payload},
            {"binary_and_close_payload_errors", t_binary_and_close_payload_errors},
            {"api_argument_errors", t_api_argument_errors})
