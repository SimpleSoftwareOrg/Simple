#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/wsframe/tests/wsframe_kit.h"
#include "lib/fmt/wsframe/wsframe.h"

enum {
    READ_BUF_CAP = 65536,
    WIRE_BUF_CAP = 65568
};

static uint8_t message_buf[READ_BUF_CAP];
static uint8_t payload_buf[READ_BUF_CAP];
static uint8_t wire_buf[WIRE_BUF_CAP];
static wsframe_reader test_reader;
static wsframe_kit_trace whole_trace;
static wsframe_kit_trace piece_trace;

static uint8_t *buf_for_cap(size_t cap) {
    return cap == 0u ? NULL : message_buf;
}

static void check_all_cuts(ctest_t *test, wsframe_bytes wire, size_t cap, size_t want_events) {
    CHECK(test, wsframe_reader_init(&test_reader, buf_for_cap(cap), cap));
    wsframe_kit_run_step(&test_reader, wire, 0u, &whole_trace);
    CHECK(test, !whole_trace.overflow);
    CHECK_EQ_U64(test, whole_trace.event_count, want_events);
    CHECK(test, wsframe_reader_init(&test_reader, buf_for_cap(cap), cap));
    wsframe_kit_run_step(&test_reader, wire, 1u, &piece_trace);
    CHECK(test, wsframe_kit_trace_equal(&whole_trace, &piece_trace));
    for (size_t cut = 0u; cut <= wire.len; cut++) {
        CHECK(test, wsframe_reader_init(&test_reader, buf_for_cap(cap), cap));
        wsframe_kit_run_split(&test_reader, wire, cut, &piece_trace);
        CHECK(test, wsframe_kit_trace_equal(&whole_trace, &piece_trace));
    }
}

static void t_reader_size_is_under_256_bytes(ctest_t *test) {
    CHECK(test, sizeof(wsframe_reader) < WSFRAME_READER_STATE_MAX);
}

static void t_rfc_masked_text_and_pong_and_ping(ctest_t *test) {
    static const uint8_t rfc_text[] = {0x81u, 0x85u, 0x37u, 0xFAu, 0x21u, 0x3Du, 0x7Fu, 0x9Fu, 0x4Du, 0x51u, 0x58u};
    static const uint8_t rfc_pong[] = {0x8Au, 0x85u, 0x37u, 0xFAu, 0x21u, 0x3Du, 0x7Fu, 0x9Fu, 0x4Du, 0x51u, 0x58u};
    static const uint8_t rfc_ping[] = {0x89u, 0x85u, 0x37u, 0xFAu, 0x21u, 0x3Du, 0x7Fu, 0x9Fu, 0x4Du, 0x51u, 0x58u};
    wsframe_reader reader;
    wsframe_event event;
    wsframe_bytes input = {rfc_text, sizeof rfc_text};
    CHECK(test, wsframe_reader_init(&reader, message_buf, sizeof message_buf));
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_EVENT);
    CHECK_EQ_I64(test, event.kind, WSFRAME_EVENT_TEXT);
    CHECK_EQ_MEM(test, event.payload.ptr, event.payload.len, "Hello", 5u);
    input = (wsframe_bytes){rfc_pong, sizeof rfc_pong};
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_EVENT);
    CHECK_EQ_I64(test, event.kind, WSFRAME_EVENT_PONG);
    CHECK_EQ_MEM(test, event.payload.ptr, event.payload.len, "Hello", 5u);
    input = (wsframe_bytes){rfc_ping, sizeof rfc_ping};
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_EVENT);
    CHECK_EQ_I64(test, event.kind, WSFRAME_EVENT_PING);
    CHECK_EQ_MEM(test, event.payload.ptr, event.payload.len, "Hello", 5u);
    check_all_cuts(test, (wsframe_bytes){rfc_text, sizeof rfc_text}, 5u, 1u);
}

static size_t pack_fragmented_with_ping(const uint8_t *ping_data, size_t ping_len) {
    size_t used = 0u;
    wsframe_frame_spec part_one = {.first_byte = 0x01u, .mask = {1u, 2u, 3u, 4u}, .payload = (const uint8_t *)"Hel", .len = 3u};
    wsframe_frame_spec ping = {.first_byte = 0x89u, .mask = {5u, 6u, 7u, 8u}, .payload = ping_data, .len = ping_len};
    wsframe_frame_spec part_two = {.first_byte = 0x80u, .mask = {9u, 10u, 11u, 12u}, .payload = (const uint8_t *)"lo", .len = 2u};
    used += wsframe_kit_pack(part_one, wire_buf + used, sizeof wire_buf - used);
    used += wsframe_kit_pack(ping, wire_buf + used, sizeof wire_buf - used);
    used += wsframe_kit_pack(part_two, wire_buf + used, sizeof wire_buf - used);
    return used;
}

static void t_ping_between_fragments_preserves_text(ctest_t *test) {
    uint8_t ping_data[WSFRAME_CONTROL_MAX];
    wsframe_reader reader;
    wsframe_event event;
    memset(ping_data, 'p', sizeof ping_data);
    size_t used = pack_fragmented_with_ping(ping_data, sizeof ping_data);
    wsframe_bytes input = {wire_buf, used};
    CHECK(test, wsframe_reader_init(&reader, message_buf, 5u));
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_EVENT);
    CHECK_EQ_I64(test, event.kind, WSFRAME_EVENT_PING);
    CHECK_EQ_MEM(test, event.payload.ptr, event.payload.len, ping_data, sizeof ping_data);
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_EVENT);
    CHECK_EQ_I64(test, event.kind, WSFRAME_EVENT_TEXT);
    CHECK_EQ_MEM(test, event.payload.ptr, event.payload.len, "Hello", 5u);
    CHECK_EQ_U64(test, reader.fragments, 1u);
    CHECK_EQ_U64(test, input.len, 0u);
    check_all_cuts(test, (wsframe_bytes){wire_buf, used}, 5u, 2u);
}

static void t_empty_fragments_and_zero_capacity(ctest_t *test) {
    static const uint8_t empty_pair[] = {0x01u, 0x80u, 1u, 2u, 3u, 4u, 0x80u, 0x80u, 5u, 6u, 7u, 8u};
    static const uint8_t empty_close[] = {0x88u, 0x80u, 1u, 2u, 3u, 4u};
    wsframe_reader reader;
    wsframe_event event;
    wsframe_bytes input = {empty_pair, sizeof empty_pair};
    CHECK(test, wsframe_reader_init(&reader, NULL, 0u));
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_EVENT);
    CHECK_EQ_I64(test, event.kind, WSFRAME_EVENT_TEXT);
    CHECK_EQ_U64(test, event.payload.len, 0u);
    input = (wsframe_bytes){empty_close, sizeof empty_close};
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_EVENT);
    CHECK_EQ_I64(test, event.kind, WSFRAME_EVENT_CLOSE);
    CHECK(test, !event.has_close_code);
    CHECK_EQ_U64(test, event.close_code, WSFRAME_CLOSE_NONE);
    check_all_cuts(test, (wsframe_bytes){empty_pair, sizeof empty_pair}, 0u, 1u);
}

static void check_text_over_limit(ctest_t *test, wsframe_bytes wire, size_t length) {
    wsframe_event event;
    wsframe_bytes input = wire;
    CHECK(test, wsframe_reader_init(&test_reader, length == 1u ? NULL : message_buf, length - 1u));
    CHECK_EQ_I64(test, wsframe_read(&test_reader, &input, &event), WSFRAME_READ_ERROR);
    CHECK_EQ_U64(test, event.close_code, WSFRAME_CLOSE_TOO_BIG);
}

static void check_text_length(ctest_t *test, size_t length) {
    wsframe_event event;
    memset(payload_buf, 'a', length);
    size_t wire_len = wsframe_kit_pack_text(payload_buf, length, wire_buf, sizeof wire_buf);
    wsframe_bytes input = {wire_buf, wire_len};
    CHECK(test, wire_len > 0u);
    CHECK(test, wsframe_reader_init(&test_reader, buf_for_cap(length), length));
    CHECK_EQ_I64(test, wsframe_read(&test_reader, &input, &event), WSFRAME_READ_EVENT);
    CHECK_EQ_I64(test, event.kind, WSFRAME_EVENT_TEXT);
    CHECK_EQ_U64(test, event.payload.len, length);
    if (length > 0u) {
        CHECK_EQ_MEM(test, event.payload.ptr, event.payload.len, payload_buf, length);
        check_text_over_limit(test, (wsframe_bytes){wire_buf, wire_len}, length);
    }
    CHECK_EQ_U64(test, input.len, 0u);
    if (length <= 127u) {
        check_all_cuts(test, (wsframe_bytes){wire_buf, wire_len}, length, 1u);
    }
}

static void t_boundary_lengths_exact_and_one_below(ctest_t *test) {
    static const size_t lengths[] = {0u, 1u, 125u, 126u, 127u, 65535u, 65536u};
    for (size_t index = 0u; index < sizeof lengths / sizeof lengths[0]; index++) {
        check_text_length(test, lengths[index]);
    }
}

static void t_close_and_nothing_after_close_or_error(ctest_t *test) {
    static const uint8_t close_and_text[] = {
        0x88u, 0x85u, 0u, 0u, 0u, 0u, 0x03u, 0xE8u, 'b', 'y', 'e',
        0x81u, 0x82u, 0u, 0u, 0u, 0u, 'o', 'k'
    };
    static const uint8_t bad_and_text[] = {0x81u, 0x02u, 'o', 'k', 0x81u, 0x82u, 0u, 0u, 0u, 0u, 'o', 'k'};
    wsframe_reader reader;
    wsframe_event event;
    wsframe_bytes input = {close_and_text, sizeof close_and_text};
    CHECK(test, wsframe_reader_init(&reader, message_buf, sizeof message_buf));
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_EVENT);
    CHECK_EQ_I64(test, event.kind, WSFRAME_EVENT_CLOSE);
    CHECK(test, event.has_close_code);
    CHECK_EQ_U64(test, event.close_code, WSFRAME_CLOSE_NORMAL);
    CHECK_EQ_MEM(test, event.payload.ptr, event.payload.len, "bye", 3u);
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_CLOSED);
    CHECK_EQ_I64(test, event.kind, WSFRAME_EVENT_NONE);
    input = (wsframe_bytes){bad_and_text, sizeof bad_and_text};
    CHECK(test, wsframe_reader_init(&reader, message_buf, sizeof message_buf));
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_ERROR);
    CHECK_EQ_U64(test, event.close_code, WSFRAME_CLOSE_PROTOCOL);
    CHECK_EQ_I64(test, wsframe_read(&reader, &input, &event), WSFRAME_READ_ERROR);
    CHECK_EQ_I64(test, event.kind, WSFRAME_EVENT_NONE);
    CHECK_EQ_U64(test, event.close_code, WSFRAME_CLOSE_PROTOCOL);
    check_all_cuts(test, (wsframe_bytes){close_and_text, sizeof close_and_text}, 16u, 1u);
}

static void t_back_to_back_stream_all_cuts(ctest_t *test) {
    static const uint8_t close_body[] = {0x0Bu, 0xB8u, 'x'};
    size_t used = 0u;
    wsframe_frame_spec ping = {.first_byte = 0x89u, .mask = {1u, 3u, 5u, 7u}, .payload = (const uint8_t *)"p", .len = 1u};
    wsframe_frame_spec text = {.first_byte = 0x81u, .mask = {2u, 4u, 6u, 8u}, .payload = (const uint8_t *)"hello", .len = 5u};
    wsframe_frame_spec pong = {.first_byte = 0x8Au, .mask = {9u, 1u, 2u, 3u}, .payload = (const uint8_t *)"q", .len = 1u};
    wsframe_frame_spec close_frame = {.first_byte = 0x88u, .mask = {4u, 5u, 6u, 7u}, .payload = close_body, .len = sizeof close_body};
    used += wsframe_kit_pack(ping, wire_buf + used, sizeof wire_buf - used);
    used += wsframe_kit_pack(text, wire_buf + used, sizeof wire_buf - used);
    used += wsframe_kit_pack(pong, wire_buf + used, sizeof wire_buf - used);
    used += wsframe_kit_pack(close_frame, wire_buf + used, sizeof wire_buf - used);
    check_all_cuts(test, (wsframe_bytes){wire_buf, used}, 16u, 4u);
}

CTEST_SUITE("wsframe_read",
            {"reader_size_is_under_256_bytes", t_reader_size_is_under_256_bytes},
            {"rfc_masked_text_and_pong_and_ping", t_rfc_masked_text_and_pong_and_ping},
            {"ping_between_fragments_preserves_text", t_ping_between_fragments_preserves_text},
            {"empty_fragments_and_zero_capacity", t_empty_fragments_and_zero_capacity},
            {"boundary_lengths_exact_and_one_below", t_boundary_lengths_exact_and_one_below},
            {"close_and_nothing_after_close_or_error", t_close_and_nothing_after_close_or_error},
            {"back_to_back_stream_all_cuts", t_back_to_back_stream_all_cuts})
