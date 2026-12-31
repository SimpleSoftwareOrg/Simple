#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/wsframe/wsframe.h"

static void t_text_head_lengths(ctest_t *test) {
    static const uint8_t head_5[] = {0x81u, 0x05u};
    static const uint8_t head_125[] = {0x81u, 0x7Du};
    static const uint8_t head_126[] = {0x81u, 0x7Eu, 0x00u, 0x7Eu};
    static const uint8_t head_127[] = {0x81u, 0x7Eu, 0x00u, 0x7Fu};
    static const uint8_t head_65535[] = {0x81u, 0x7Eu, 0xFFu, 0xFFu};
    static const uint8_t head_65536[] = {0x81u, 0x7Fu, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x01u, 0x00u, 0x00u};
    uint8_t out[WSFRAME_TEXT_HEAD_MAX];
    CHECK_EQ_U64(test, wsframe_write_text_head(0u, out, sizeof out), 2u);
    CHECK_EQ_U64(test, out[0], 0x81u);
    CHECK_EQ_U64(test, out[1], 0x00u);
    CHECK_EQ_U64(test, wsframe_write_text_head(5u, out, sizeof out), 2u);
    CHECK_EQ_MEM(test, out, 2u, head_5, sizeof head_5);
    CHECK_EQ_U64(test, wsframe_write_text_head(125u, out, sizeof out), 2u);
    CHECK_EQ_MEM(test, out, 2u, head_125, sizeof head_125);
    CHECK_EQ_U64(test, wsframe_write_text_head(126u, out, sizeof out), 4u);
    CHECK_EQ_MEM(test, out, 4u, head_126, sizeof head_126);
    CHECK_EQ_U64(test, wsframe_write_text_head(127u, out, sizeof out), 4u);
    CHECK_EQ_MEM(test, out, 4u, head_127, sizeof head_127);
    CHECK_EQ_U64(test, wsframe_write_text_head(65535u, out, sizeof out), 4u);
    CHECK_EQ_MEM(test, out, 4u, head_65535, sizeof head_65535);
    CHECK_EQ_U64(test, wsframe_write_text_head(65536u, out, sizeof out), 10u);
    CHECK_EQ_MEM(test, out, 10u, head_65536, sizeof head_65536);
}

static void t_text_head_limits_and_room(ctest_t *test) {
    static const uint8_t head_max[] = {0x81u, 0x7Fu, 0x7Fu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu};
    uint8_t out[WSFRAME_TEXT_HEAD_MAX];
    uint8_t guard[WSFRAME_TEXT_HEAD_MAX];
    memset(out, 0xCC, sizeof out);
    memset(guard, 0xCC, sizeof guard);
    CHECK_EQ_U64(test, wsframe_write_text_head(0x8000000000000000ull, out, sizeof out), 0u);
    CHECK_EQ_U64(test, wsframe_write_text_head(5u, NULL, sizeof out), 0u);
    CHECK_EQ_U64(test, wsframe_write_text_head(5u, out, 1u), 0u);
    CHECK_EQ_U64(test, wsframe_write_text_head(126u, out, 3u), 0u);
    CHECK_EQ_U64(test, wsframe_write_text_head(65536u, out, 9u), 0u);
    CHECK_EQ_MEM(test, out, sizeof out, guard, sizeof guard);
    CHECK_EQ_U64(test, wsframe_write_text_head(0x7FFFFFFFFFFFFFFFull, out, sizeof out), 10u);
    CHECK_EQ_MEM(test, out, 10u, head_max, sizeof head_max);
}

static void t_ping_and_pong_unmasked(ctest_t *test) {
    static const uint8_t expected_ping[] = {0x89u, 0x05u, 'H', 'e', 'l', 'l', 'o'};
    static const uint8_t expected_pong[] = {0x8Au, 0x05u, 'H', 'e', 'l', 'l', 'o'};
    uint8_t payload[WSFRAME_CONTROL_MAX + 1u];
    uint8_t out[WSFRAME_CONTROL_FRAME_MAX];
    memset(payload, 'x', sizeof payload);
    wsframe_bytes hello = {.ptr = (const uint8_t *)"Hello", .len = 5u};
    wsframe_bytes empty = {.ptr = NULL, .len = 0u};
    wsframe_bytes max_data = {.ptr = payload, .len = WSFRAME_CONTROL_MAX};
    wsframe_bytes too_long = {.ptr = payload, .len = WSFRAME_CONTROL_MAX + 1u};
    CHECK_EQ_U64(test, wsframe_write_ping(hello, out, sizeof out), sizeof expected_ping);
    CHECK_EQ_MEM(test, out, sizeof expected_ping, expected_ping, sizeof expected_ping);
    CHECK_EQ_U64(test, wsframe_write_pong(hello, out, sizeof out), sizeof expected_pong);
    CHECK_EQ_MEM(test, out, sizeof expected_pong, expected_pong, sizeof expected_pong);
    CHECK_EQ_U64(test, wsframe_write_ping(empty, out, sizeof out), 2u);
    CHECK_EQ_U64(test, out[0], 0x89u);
    CHECK_EQ_U64(test, out[1], 0x00u);
    CHECK_EQ_U64(test, wsframe_write_pong(max_data, out, sizeof out), WSFRAME_CONTROL_FRAME_MAX);
    CHECK_EQ_U64(test, out[1], 125u);
    CHECK_EQ_U64(test, wsframe_write_ping(too_long, out, sizeof out), 0u);
    CHECK_EQ_U64(test, wsframe_write_pong(too_long, out, sizeof out), 0u);
    CHECK_EQ_U64(test, wsframe_write_ping(hello, out, 6u), 0u);
    CHECK_EQ_U64(test, wsframe_write_pong((wsframe_bytes){NULL, 1u}, out, sizeof out), 0u);
}

static void t_close_valid_cases(ctest_t *test) {
    static const uint8_t expected_bye[] = {0x88u, 0x05u, 0x03u, 0xE8u, 'b', 'y', 'e'};
    uint8_t reason_buf[WSFRAME_CLOSE_REASON_MAX];
    uint8_t out[WSFRAME_CONTROL_FRAME_MAX];
    memset(reason_buf, 'r', sizeof reason_buf);
    wsframe_bytes empty = {.ptr = NULL, .len = 0u};
    wsframe_bytes bye = {.ptr = (const uint8_t *)"bye", .len = 3u};
    wsframe_bytes max_reason = {.ptr = reason_buf, .len = WSFRAME_CLOSE_REASON_MAX};
    CHECK_EQ_U64(test, wsframe_write_close(WSFRAME_CLOSE_NONE, empty, out, sizeof out), 2u);
    CHECK_EQ_U64(test, out[0], 0x88u);
    CHECK_EQ_U64(test, out[1], 0x00u);
    CHECK_EQ_U64(test, wsframe_write_close(WSFRAME_CLOSE_NORMAL, empty, out, sizeof out), 4u);
    CHECK_EQ_U64(test, out[1], 0x02u);
    CHECK_EQ_U64(test, wsframe_write_close(WSFRAME_CLOSE_NORMAL, bye, out, sizeof out), sizeof expected_bye);
    CHECK_EQ_MEM(test, out, sizeof expected_bye, expected_bye, sizeof expected_bye);
    CHECK_EQ_U64(test, wsframe_write_close(WSFRAME_CLOSE_GOING_AWAY, max_reason, out, sizeof out), WSFRAME_CONTROL_FRAME_MAX);
    CHECK_EQ_U64(test, out[1], 125u);
    CHECK_EQ_U64(test, wsframe_write_close(3000u, empty, out, sizeof out), 4u);
    CHECK_EQ_U64(test, wsframe_write_close(4999u, empty, out, sizeof out), 4u);
}

static void t_close_invalid_cases(ctest_t *test) {
    static const uint16_t bad_codes[] = {1u, 999u, 1004u, 1005u, 1006u, 1012u, 1015u, 2999u, 5000u};
    static const uint8_t bad_utf8[] = {0xC3u, 0x28u};
    uint8_t long_reason[WSFRAME_CLOSE_REASON_MAX + 1u];
    uint8_t out[WSFRAME_CONTROL_FRAME_MAX];
    memset(long_reason, 'x', sizeof long_reason);
    wsframe_bytes empty = {.ptr = NULL, .len = 0u};
    wsframe_bytes bye = {.ptr = (const uint8_t *)"bye", .len = 3u};
    for (size_t index = 0u; index < sizeof bad_codes / sizeof bad_codes[0]; index++) {
        CHECK_EQ_U64(test, wsframe_write_close(bad_codes[index], empty, out, sizeof out), 0u);
    }
    CHECK_EQ_U64(test, wsframe_write_close(WSFRAME_CLOSE_NONE, bye, out, sizeof out), 0u);
    CHECK_EQ_U64(test, wsframe_write_close(WSFRAME_CLOSE_NORMAL, (wsframe_bytes){long_reason, sizeof long_reason}, out, sizeof out), 0u);
    CHECK_EQ_U64(test, wsframe_write_close(WSFRAME_CLOSE_NORMAL, (wsframe_bytes){bad_utf8, sizeof bad_utf8}, out, sizeof out), 0u);
    CHECK_EQ_U64(test, wsframe_write_close(WSFRAME_CLOSE_NORMAL, bye, out, 6u), 0u);
    CHECK_EQ_U64(test, wsframe_write_close(WSFRAME_CLOSE_NORMAL, empty, NULL, sizeof out), 0u);
    CHECK_EQ_U64(test, wsframe_write_close(WSFRAME_CLOSE_NORMAL, (wsframe_bytes){NULL, 1u}, out, sizeof out), 0u);
}

CTEST_SUITE("wsframe_write",
            {"text_head_lengths", t_text_head_lengths},
            {"text_head_limits_and_room", t_text_head_limits_and_room},
            {"ping_and_pong_unmasked", t_ping_and_pong_unmasked},
            {"close_valid_cases", t_close_valid_cases},
            {"close_invalid_cases", t_close_invalid_cases})
