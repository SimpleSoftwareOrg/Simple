#ifndef LIB_FMT_WSFRAME_WSFRAME_H
#define LIB_FMT_WSFRAME_WSFRAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum {
    WSFRAME_KEY_BYTES = 16,
    WSFRAME_KEY_BASE64_BYTES = 24,
    WSFRAME_ACCEPT_BASE64_BYTES = 28,
    WSFRAME_HANDSHAKE_REPLY_BYTES = 129,
    WSFRAME_CONTROL_MAX = 125,
    WSFRAME_CLOSE_REASON_MAX = 123,
    WSFRAME_TEXT_HEAD_MAX = 10,
    WSFRAME_CONTROL_FRAME_MAX = 127,
    WSFRAME_READER_STATE_MAX = 256
};

enum {
    WSFRAME_CLOSE_NONE = 0,
    WSFRAME_CLOSE_NORMAL = 1000,
    WSFRAME_CLOSE_GOING_AWAY = 1001,
    WSFRAME_CLOSE_PROTOCOL = 1002,
    WSFRAME_CLOSE_UNSUPPORTED = 1003,
    WSFRAME_CLOSE_BAD_DATA = 1007,
    WSFRAME_CLOSE_POLICY = 1008,
    WSFRAME_CLOSE_TOO_BIG = 1009,
    WSFRAME_CLOSE_EXTENSION = 1010,
    WSFRAME_CLOSE_INTERNAL = 1011
};

typedef enum wsframe_handshake_rc {
    WSFRAME_HANDSHAKE_OK = 0,
    WSFRAME_HANDSHAKE_BAD_ARG,
    WSFRAME_HANDSHAKE_BAD_UPGRADE,
    WSFRAME_HANDSHAKE_BAD_CONNECTION,
    WSFRAME_HANDSHAKE_BAD_VERSION,
    WSFRAME_HANDSHAKE_BAD_KEY,
    WSFRAME_HANDSHAKE_BAD_ORIGIN,
    WSFRAME_HANDSHAKE_NO_ROOM
} wsframe_handshake_rc;

typedef struct wsframe_request {
    core_str_t upgrade;
    core_str_t connection;
    core_str_t key;
    core_str_t version;
    core_str_t origin;
} wsframe_request;

typedef struct wsframe_bytes {
    const uint8_t *ptr;
    size_t len;
} wsframe_bytes;

typedef enum wsframe_read_rc {
    WSFRAME_READ_NEED_MORE = 0,
    WSFRAME_READ_EVENT,
    WSFRAME_READ_ERROR,
    WSFRAME_READ_CLOSED
} wsframe_read_rc;

typedef enum wsframe_event_kind {
    WSFRAME_EVENT_NONE = 0,
    WSFRAME_EVENT_TEXT,
    WSFRAME_EVENT_PING,
    WSFRAME_EVENT_PONG,
    WSFRAME_EVENT_CLOSE
} wsframe_event_kind;

typedef struct wsframe_event {
    wsframe_event_kind kind;
    uint16_t close_code;
    bool has_close_code;
    uint8_t reserved;
    wsframe_bytes payload;
} wsframe_event;

typedef struct wsframe_reader {
    uint8_t *message_buf;
    size_t message_cap;
    size_t message_len;
    uint64_t frame_len;
    uint64_t frame_offset;
    uint64_t length_value;
    uint16_t close_code;
    uint8_t control_buf[WSFRAME_CONTROL_MAX];
    uint8_t mask[4];
    uint8_t state;
    uint8_t opcode;
    uint8_t head_count;
    uint8_t head_need;
    uint8_t control_len;
    uint8_t flags;
    uint32_t fragments;
} wsframe_reader;

_Static_assert(sizeof(wsframe_reader) < WSFRAME_READER_STATE_MAX, "wsframe_reader must stay under 256 bytes");

__attribute__((warn_unused_result)) wsframe_handshake_rc wsframe_handshake(
    const wsframe_request *request, core_str_t allowed_origin, uint8_t *out, size_t out_cap);

__attribute__((warn_unused_result)) bool wsframe_reader_init(
    wsframe_reader *reader, uint8_t *message_buf, size_t message_cap);

__attribute__((warn_unused_result)) wsframe_read_rc wsframe_read(
    wsframe_reader *reader, wsframe_bytes *input, wsframe_event *event);

__attribute__((warn_unused_result)) size_t wsframe_write_text_head(
    uint64_t payload_len, uint8_t *out, size_t out_cap);

__attribute__((warn_unused_result)) size_t wsframe_write_ping(
    wsframe_bytes payload, uint8_t *out, size_t out_cap);

__attribute__((warn_unused_result)) size_t wsframe_write_pong(
    wsframe_bytes payload, uint8_t *out, size_t out_cap);

__attribute__((warn_unused_result)) size_t wsframe_write_close(
    uint16_t code, wsframe_bytes reason, uint8_t *out, size_t out_cap);

#endif
