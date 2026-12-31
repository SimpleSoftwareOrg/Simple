#include "lib/fmt/wsframe/wsframe.h"

#include <string.h>

#include "lib/fmt/wsframe/src/wsframe_rules.h"

enum {
    WSFRAME_STATE_UNINIT = 0,
    WSFRAME_STATE_HEAD_FIRST,
    WSFRAME_STATE_HEAD_SECOND,
    WSFRAME_STATE_EXT_LEN,
    WSFRAME_STATE_MASK,
    WSFRAME_STATE_PAYLOAD,
    WSFRAME_STATE_CLOSED,
    WSFRAME_STATE_FAILED
};

enum {
    WSFRAME_FLAG_FIN = 1,
    WSFRAME_FLAG_IN_MESSAGE = 2,
    WSFRAME_FLAG_CONTROL = 4
};

static void clear_event(wsframe_event *event) {
    event->kind = WSFRAME_EVENT_NONE;
    event->close_code = 0u;
    event->has_close_code = false;
    event->reserved = 0u;
    event->payload = (wsframe_bytes){NULL, 0u};
}

static wsframe_read_rc fail_reader(wsframe_reader *reader, wsframe_event *event, uint16_t code) {
    reader->state = WSFRAME_STATE_FAILED;
    reader->close_code = code;
    clear_event(event);
    event->close_code = code;
    event->has_close_code = true;
    return WSFRAME_READ_ERROR;
}

static uint8_t consume_byte(wsframe_bytes *input) {
    uint8_t byte = input->ptr[0];
    input->ptr++;
    input->len--;
    return byte;
}

static bool opcode_known(uint8_t opcode) {
    return opcode <= WSFRAME_OP_BINARY || (opcode >= WSFRAME_OP_CLOSE && opcode <= WSFRAME_OP_PONG);
}

static bool opcode_allowed(const wsframe_reader *reader, uint8_t opcode, bool fin) {
    bool in_message = (reader->flags & WSFRAME_FLAG_IN_MESSAGE) != 0u;
    if (opcode >= WSFRAME_OP_CLOSE) {
        return fin;
    }
    if (opcode == WSFRAME_OP_CONT) {
        return in_message;
    }
    return !in_message;
}

static wsframe_read_rc step_head_first(wsframe_reader *reader, uint8_t byte, wsframe_event *event) {
    bool fin = (byte & WSFRAME_FIN_BIT) != 0u;
    uint8_t opcode = (uint8_t)(byte & WSFRAME_OPCODE_MASK);
    if ((byte & WSFRAME_RSV_MASK) != 0u || !opcode_known(opcode) || !opcode_allowed(reader, opcode, fin)) {
        return fail_reader(reader, event, WSFRAME_CLOSE_PROTOCOL);
    }
    reader->opcode = opcode;
    reader->flags = (uint8_t)(reader->flags & WSFRAME_FLAG_IN_MESSAGE);
    if (fin) {
        reader->flags = (uint8_t)(reader->flags | WSFRAME_FLAG_FIN);
    }
    if (opcode >= WSFRAME_OP_CLOSE) {
        reader->flags = (uint8_t)(reader->flags | WSFRAME_FLAG_CONTROL);
    }
    reader->state = WSFRAME_STATE_HEAD_SECOND;
    return WSFRAME_READ_NEED_MORE;
}

static wsframe_read_rc check_frame_ready(wsframe_reader *reader, wsframe_event *event) {
    if (reader->opcode == WSFRAME_OP_BINARY) {
        return fail_reader(reader, event, WSFRAME_CLOSE_UNSUPPORTED);
    }
    if (reader->opcode == WSFRAME_OP_CLOSE && reader->frame_len == 1u) {
        return fail_reader(reader, event, WSFRAME_CLOSE_PROTOCOL);
    }
    if ((reader->flags & WSFRAME_FLAG_CONTROL) == 0u && reader->frame_len > (uint64_t)(reader->message_cap - reader->message_len)) {
        return fail_reader(reader, event, WSFRAME_CLOSE_TOO_BIG);
    }
    reader->head_count = 0u;
    reader->head_need = 4u;
    reader->state = WSFRAME_STATE_MASK;
    return WSFRAME_READ_NEED_MORE;
}

static wsframe_read_rc step_head_second(wsframe_reader *reader, uint8_t byte, wsframe_event *event) {
    uint8_t len_code = (uint8_t)(byte & WSFRAME_LEN_MASK);
    bool control = (reader->flags & WSFRAME_FLAG_CONTROL) != 0u;
    if ((byte & WSFRAME_MASK_BIT) == 0u || (control && len_code > WSFRAME_LENGTH_SINGLE_MAX)) {
        return fail_reader(reader, event, WSFRAME_CLOSE_PROTOCOL);
    }
    if (len_code <= WSFRAME_LENGTH_SINGLE_MAX) {
        reader->frame_len = len_code;
        return check_frame_ready(reader, event);
    }
    reader->length_value = 0u;
    reader->head_count = 0u;
    reader->head_need = len_code == WSFRAME_LENGTH_16_CODE ? 2u : 8u;
    reader->state = WSFRAME_STATE_EXT_LEN;
    return WSFRAME_READ_NEED_MORE;
}

static bool ext_len_valid(const wsframe_reader *reader) {
    if (reader->head_need == 2u) {
        return reader->length_value >= WSFRAME_LENGTH_16_CODE;
    }
    return reader->length_value <= wsframe_length_max() && reader->length_value >= WSFRAME_LENGTH_64_MIN;
}

static wsframe_read_rc step_ext_len(wsframe_reader *reader, uint8_t byte, wsframe_event *event) {
    if (reader->head_need == 8u && reader->head_count == 0u && (byte & WSFRAME_FIN_BIT) != 0u) {
        return fail_reader(reader, event, WSFRAME_CLOSE_PROTOCOL);
    }
    reader->length_value = (reader->length_value << 8u) | byte;
    reader->head_count++;
    if (reader->head_count < reader->head_need) {
        return WSFRAME_READ_NEED_MORE;
    }
    if (!ext_len_valid(reader)) {
        return fail_reader(reader, event, WSFRAME_CLOSE_PROTOCOL);
    }
    reader->frame_len = reader->length_value;
    return check_frame_ready(reader, event);
}

static wsframe_read_rc step_mask(wsframe_reader *reader, uint8_t byte) {
    reader->mask[reader->head_count++] = byte;
    if (reader->head_count == reader->head_need) {
        reader->frame_offset = 0u;
        reader->control_len = 0u;
        reader->state = WSFRAME_STATE_PAYLOAD;
    }
    return WSFRAME_READ_NEED_MORE;
}

static void unmask_bytes(wsframe_reader *reader, wsframe_bytes *input) {
    uint64_t left = reader->frame_len - reader->frame_offset;
    size_t take = (uint64_t)input->len < left ? input->len : (size_t)left;
    bool control = (reader->flags & WSFRAME_FLAG_CONTROL) != 0u;
    uint8_t *dest = control ? reader->control_buf + reader->control_len : reader->message_buf + reader->message_len;
    for (size_t index = 0u; index < take; index++) {
        dest[index] = (uint8_t)(input->ptr[index] ^ reader->mask[(reader->frame_offset + index) & 3u]);
    }
    input->ptr += take;
    input->len -= take;
    reader->frame_offset += take;
    if (control) {
        reader->control_len = (uint8_t)(reader->control_len + take);
    } else {
        reader->message_len += take;
    }
}

static wsframe_read_rc finish_data(wsframe_reader *reader, wsframe_event *event) {
    size_t length = reader->message_len;
    reader->state = WSFRAME_STATE_HEAD_FIRST;
    if ((reader->flags & WSFRAME_FLAG_FIN) == 0u) {
        reader->flags = (uint8_t)(reader->flags | WSFRAME_FLAG_IN_MESSAGE);
        return WSFRAME_READ_NEED_MORE;
    }
    reader->flags = (uint8_t)(reader->flags & ~WSFRAME_FLAG_IN_MESSAGE);
    if (!wsframe_utf8_valid(reader->message_buf, length)) {
        return fail_reader(reader, event, WSFRAME_CLOSE_BAD_DATA);
    }
    reader->message_len = 0u;
    clear_event(event);
    event->kind = WSFRAME_EVENT_TEXT;
    event->payload = (wsframe_bytes){length == 0u ? NULL : reader->message_buf, length};
    return WSFRAME_READ_EVENT;
}

static uint16_t check_close_payload(const uint8_t *buf, size_t length, uint16_t *code_out) {
    uint16_t code;
    *code_out = WSFRAME_CLOSE_NONE;
    if (length == 0u) {
        return WSFRAME_CLOSE_NONE;
    }
    if (length == 1u) {
        return WSFRAME_CLOSE_PROTOCOL;
    }
    code = (uint16_t)(((uint16_t)buf[0] << 8u) | buf[1]);
    if (!wsframe_close_code_valid(code)) {
        return WSFRAME_CLOSE_PROTOCOL;
    }
    if (!wsframe_utf8_valid(buf + 2u, length - 2u)) {
        return WSFRAME_CLOSE_BAD_DATA;
    }
    *code_out = code;
    return WSFRAME_CLOSE_NONE;
}

static wsframe_read_rc finish_close(wsframe_reader *reader, wsframe_event *event) {
    size_t length = reader->control_len;
    uint16_t code = WSFRAME_CLOSE_NONE;
    uint16_t error = check_close_payload(reader->control_buf, length, &code);
    if (error != WSFRAME_CLOSE_NONE) {
        return fail_reader(reader, event, error);
    }
    reader->state = WSFRAME_STATE_CLOSED;
    clear_event(event);
    event->kind = WSFRAME_EVENT_CLOSE;
    event->close_code = code;
    event->has_close_code = length >= 2u;
    event->payload = (wsframe_bytes){length > 2u ? reader->control_buf + 2u : NULL, length > 2u ? length - 2u : 0u};
    return WSFRAME_READ_EVENT;
}

static wsframe_read_rc finish_frame(wsframe_reader *reader, wsframe_event *event) {
    if ((reader->flags & WSFRAME_FLAG_CONTROL) == 0u) {
        return finish_data(reader, event);
    }
    if (reader->opcode == WSFRAME_OP_CLOSE) {
        return finish_close(reader, event);
    }
    reader->state = WSFRAME_STATE_HEAD_FIRST;
    clear_event(event);
    event->kind = reader->opcode == WSFRAME_OP_PING ? WSFRAME_EVENT_PING : WSFRAME_EVENT_PONG;
    event->payload = (wsframe_bytes){reader->control_len == 0u ? NULL : reader->control_buf, reader->control_len};
    return WSFRAME_READ_EVENT;
}

static wsframe_read_rc step_reader(wsframe_reader *reader, wsframe_bytes *input, wsframe_event *event) {
    if (reader->state == WSFRAME_STATE_PAYLOAD) {
        if (reader->frame_offset < reader->frame_len) {
            unmask_bytes(reader, input);
        }
        return reader->frame_offset == reader->frame_len ? finish_frame(reader, event) : WSFRAME_READ_NEED_MORE;
    }
    uint8_t byte = consume_byte(input);
    if (reader->state == WSFRAME_STATE_HEAD_FIRST) {
        return step_head_first(reader, byte, event);
    }
    if (reader->state == WSFRAME_STATE_HEAD_SECOND) {
        return step_head_second(reader, byte, event);
    }
    if (reader->state == WSFRAME_STATE_EXT_LEN) {
        return step_ext_len(reader, byte, event);
    }
    return step_mask(reader, byte);
}

bool wsframe_reader_init(wsframe_reader *reader, uint8_t *message_buf, size_t message_cap) {
    if (reader == NULL || (message_buf == NULL && message_cap > 0u)) {
        return false;
    }
    memset(reader, 0, sizeof *reader);
    reader->message_buf = message_buf;
    reader->message_cap = message_cap;
    reader->state = WSFRAME_STATE_HEAD_FIRST;
    return true;
}

static bool read_args_valid(const wsframe_reader *reader, const wsframe_bytes *input, const wsframe_event *event) {
    return reader != NULL && input != NULL && event != NULL && (input->ptr != NULL || input->len == 0u);
}

static bool terminal_state(const wsframe_reader *reader, wsframe_event *event, wsframe_read_rc *out_rc) {
    if (reader->state == WSFRAME_STATE_FAILED || reader->state == WSFRAME_STATE_UNINIT) {
        event->close_code = reader->state == WSFRAME_STATE_FAILED ? reader->close_code : WSFRAME_CLOSE_INTERNAL;
        event->has_close_code = true;
        *out_rc = WSFRAME_READ_ERROR;
        return true;
    }
    if (reader->state == WSFRAME_STATE_CLOSED) {
        *out_rc = WSFRAME_READ_CLOSED;
        return true;
    }
    return false;
}

static bool more_work(const wsframe_reader *reader, const wsframe_bytes *input) {
    return input->len > 0u || (reader->state == WSFRAME_STATE_PAYLOAD && reader->frame_offset == reader->frame_len);
}

wsframe_read_rc wsframe_read(wsframe_reader *reader, wsframe_bytes *input, wsframe_event *event) {
    wsframe_read_rc result = WSFRAME_READ_NEED_MORE;
    if (event != NULL) {
        clear_event(event);
    }
    if (!read_args_valid(reader, input, event)) {
        return WSFRAME_READ_ERROR;
    }
    if (terminal_state(reader, event, &result)) {
        return result;
    }
    while (more_work(reader, input)) {
        result = step_reader(reader, input, event);
        if (result != WSFRAME_READ_NEED_MORE) {
            return result;
        }
    }
    return WSFRAME_READ_NEED_MORE;
}
