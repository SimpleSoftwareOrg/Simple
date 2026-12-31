#include "lib/fmt/wsframe/wsframe.h"

#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/wsframe/src/wsframe_rules.h"

enum {
    WSFRAME_HEAD_BASE_BYTES = 2,
    WSFRAME_CLOSE_CODE_BYTES = 2,
    WSFRAME_HEAD_16_BYTES = WSFRAME_HEAD_BASE_BYTES + WSFRAME_CLOSE_CODE_BYTES,
    WSFRAME_CLOSE_HEAD_BYTES = WSFRAME_HEAD_BASE_BYTES + WSFRAME_CLOSE_CODE_BYTES
};

static uint8_t final_head_byte(uint8_t opcode) {
    return core_at_most_u8((uint64_t)WSFRAME_FIN_BIT | opcode, UINT8_MAX);
}

static size_t write_control(uint8_t opcode, wsframe_bytes payload, uint8_t *out, size_t out_cap) {
    if (out == NULL || !wsframe_bytes_valid(payload) || payload.len > WSFRAME_CONTROL_MAX) {
        return 0u;
    }
    size_t needed = WSFRAME_HEAD_BASE_BYTES + payload.len;
    if (out_cap < needed) {
        return 0u;
    }
    out[0] = final_head_byte(opcode);
    out[1] = core_at_most_u8(payload.len, WSFRAME_CONTROL_MAX);
    if (payload.len > 0u) {
        memcpy(out + WSFRAME_HEAD_BASE_BYTES, payload.ptr, payload.len);
    }
    return needed;
}

static size_t write_text_head_16(uint64_t payload_len, uint8_t *out, size_t out_cap) {
    if (out_cap < WSFRAME_HEAD_16_BYTES) {
        return 0u;
    }
    out[0] = final_head_byte(WSFRAME_OP_TEXT);
    out[1] = WSFRAME_LENGTH_16_CODE;
    wsframe_put_be16(out + WSFRAME_HEAD_BASE_BYTES, core_at_most_u16(payload_len, WSFRAME_LENGTH_16_MAX));
    return WSFRAME_HEAD_16_BYTES;
}

static size_t write_text_head_64(uint64_t payload_len, uint8_t *out, size_t out_cap) {
    if (out_cap < WSFRAME_TEXT_HEAD_MAX) {
        return 0u;
    }
    out[0] = final_head_byte(WSFRAME_OP_TEXT);
    out[1] = WSFRAME_LENGTH_64_CODE;
    wsframe_put_be64(out + WSFRAME_HEAD_BASE_BYTES, payload_len);
    return WSFRAME_TEXT_HEAD_MAX;
}

size_t wsframe_write_text_head(uint64_t payload_len, uint8_t *out, size_t out_cap) {
    if (out == NULL || payload_len > wsframe_length_max()) {
        return 0u;
    }
    if (payload_len <= WSFRAME_LENGTH_SINGLE_MAX) {
        if (out_cap < WSFRAME_HEAD_BASE_BYTES) {
            return 0u;
        }
        out[0] = final_head_byte(WSFRAME_OP_TEXT);
        out[1] = core_at_most_u8(payload_len, WSFRAME_LENGTH_SINGLE_MAX);
        return WSFRAME_HEAD_BASE_BYTES;
    }
    if (payload_len <= WSFRAME_LENGTH_16_MAX) {
        return write_text_head_16(payload_len, out, out_cap);
    }
    return write_text_head_64(payload_len, out, out_cap);
}

size_t wsframe_write_ping(wsframe_bytes payload, uint8_t *out, size_t out_cap) {
    return write_control(WSFRAME_OP_PING, payload, out, out_cap);
}

size_t wsframe_write_pong(wsframe_bytes payload, uint8_t *out, size_t out_cap) {
    return write_control(WSFRAME_OP_PONG, payload, out, out_cap);
}

static size_t write_empty_close(wsframe_bytes reason, uint8_t *out, size_t out_cap) {
    if (reason.len > 0u || out_cap < WSFRAME_HEAD_BASE_BYTES) {
        return 0u;
    }
    out[0] = final_head_byte(WSFRAME_OP_CLOSE);
    out[1] = 0u;
    return WSFRAME_HEAD_BASE_BYTES;
}

static bool close_body_valid(uint16_t code, wsframe_bytes reason, size_t out_cap) {
    if (!wsframe_close_code_valid(code) || reason.len > WSFRAME_CLOSE_REASON_MAX) {
        return false;
    }
    if (out_cap < WSFRAME_CLOSE_HEAD_BYTES + reason.len) {
        return false;
    }
    return wsframe_utf8_valid(reason.ptr, reason.len);
}

size_t wsframe_write_close(uint16_t code, wsframe_bytes reason, uint8_t *out, size_t out_cap) {
    if (out == NULL || !wsframe_bytes_valid(reason)) {
        return 0u;
    }
    if (code == WSFRAME_CLOSE_NONE) {
        return write_empty_close(reason, out, out_cap);
    }
    if (!close_body_valid(code, reason, out_cap)) {
        return 0u;
    }
    out[0] = final_head_byte(WSFRAME_OP_CLOSE);
    out[1] = core_at_most_u8(WSFRAME_CLOSE_CODE_BYTES + reason.len, WSFRAME_CONTROL_MAX);
    wsframe_put_be16(out + WSFRAME_HEAD_BASE_BYTES, code);
    if (reason.len > 0u) {
        memcpy(out + WSFRAME_CLOSE_HEAD_BYTES, reason.ptr, reason.len);
    }
    return WSFRAME_CLOSE_HEAD_BYTES + reason.len;
}
