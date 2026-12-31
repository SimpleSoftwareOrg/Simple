#include "lib/fmt/wsframe/tests/wsframe_kit.h"

#include <string.h>

static void trace_put(wsframe_kit_trace *trace, const uint8_t *bytes, size_t len) {
    if (len == 0u || trace->overflow) {
        return;
    }
    if (len > WSFRAME_KIT_TRACE_MAX - trace->len) {
        trace->overflow = true;
        return;
    }
    memcpy(trace->data + trace->len, bytes, len);
    trace->len += len;
}

static void trace_put_u64(wsframe_kit_trace *trace, uint64_t value) {
    uint8_t encoded[8];
    for (size_t index = 0u; index < 8u; index++) {
        encoded[index] = (uint8_t)((value >> (index * 8u)) & 0xFFu);
    }
    trace_put(trace, encoded, sizeof encoded);
}

static size_t write_masked_head(uint8_t first_byte, size_t len, uint8_t *out, size_t out_cap) {
    if (len <= 125u && out_cap >= 2u) {
        out[0] = first_byte;
        out[1] = (uint8_t)(0x80u | len);
        return 2u;
    }
    if (len <= 65535u && out_cap >= 4u) {
        out[0] = first_byte;
        out[1] = 0xFEu;
        out[2] = (uint8_t)((len >> 8u) & 0xFFu);
        out[3] = (uint8_t)(len & 0xFFu);
        return 4u;
    }
    if (len > 65535u && out_cap >= 10u) {
        out[0] = first_byte;
        out[1] = 0xFFu;
        for (size_t index = 0u; index < 8u; index++) {
            out[2u + index] = (uint8_t)(((uint64_t)len >> ((7u - index) * 8u)) & 0xFFu);
        }
        return 10u;
    }
    return 0u;
}

size_t wsframe_kit_pack(wsframe_frame_spec spec, uint8_t *out, size_t out_cap) {
    size_t head_len = write_masked_head(spec.first_byte, spec.len, out, out_cap);
    if (head_len == 0u || out_cap - head_len < 4u + spec.len) {
        return 0u;
    }
    memcpy(out + head_len, spec.mask, 4u);
    for (size_t index = 0u; index < spec.len; index++) {
        out[head_len + 4u + index] = (uint8_t)(spec.payload[index] ^ spec.mask[index & 3u]);
    }
    return head_len + 4u + spec.len;
}

size_t wsframe_kit_pack_text(const uint8_t *payload, size_t len, uint8_t *out, size_t out_cap) {
    wsframe_frame_spec spec = {.first_byte = 0x81u, .mask = {0x37u, 0xFAu, 0x21u, 0x3Du}, .payload = payload, .len = len};
    return wsframe_kit_pack(spec, out, out_cap);
}

void wsframe_kit_record(wsframe_kit_trace *trace, const wsframe_event *event) {
    uint8_t header[4];
    header[0] = (uint8_t)event->kind;
    header[1] = (uint8_t)(event->has_close_code ? 1u : 0u);
    header[2] = (uint8_t)((event->close_code >> 8u) & 0xFFu);
    header[3] = (uint8_t)(event->close_code & 0xFFu);
    trace_put(trace, header, sizeof header);
    trace_put_u64(trace, (uint64_t)event->payload.len);
    trace_put(trace, event->payload.ptr, event->payload.len);
    trace->event_count++;
}

static bool pump_piece(wsframe_reader *reader, wsframe_bytes piece, wsframe_kit_trace *trace) {
    wsframe_event event;
    wsframe_read_rc result;
    for (;;) {
        result = wsframe_read(reader, &piece, &event);
        if (result == WSFRAME_READ_NEED_MORE) {
            trace->last_rc = result;
            return true;
        }
        if (result == WSFRAME_READ_EVENT) {
            wsframe_kit_record(trace, &event);
            continue;
        }
        trace->last_rc = result;
        trace->close_code = event.close_code;
        return false;
    }
}

void wsframe_kit_run_step(wsframe_reader *reader, wsframe_bytes input, size_t step, wsframe_kit_trace *trace) {
    size_t offset = 0u;
    size_t chunk = step == 0u ? input.len : step;
    memset(trace, 0, sizeof *trace);
    if (input.len == 0u) {
        (void)pump_piece(reader, input, trace);
        return;
    }
    while (offset < input.len) {
        size_t take = input.len - offset < chunk ? input.len - offset : chunk;
        wsframe_bytes piece = {.ptr = input.ptr + offset, .len = take};
        offset += take;
        if (!pump_piece(reader, piece, trace)) {
            return;
        }
    }
}

void wsframe_kit_run_split(wsframe_reader *reader, wsframe_bytes input, size_t split_at, wsframe_kit_trace *trace) {
    wsframe_bytes first = {.ptr = split_at == 0u ? NULL : input.ptr, .len = split_at};
    wsframe_bytes second = {.ptr = split_at == input.len ? NULL : input.ptr + split_at, .len = input.len - split_at};
    memset(trace, 0, sizeof *trace);
    if (pump_piece(reader, first, trace)) {
        (void)pump_piece(reader, second, trace);
    }
}

bool wsframe_kit_trace_equal(const wsframe_kit_trace *first, const wsframe_kit_trace *second) {
    if (first->overflow || second->overflow) {
        return false;
    }
    if (first->len != second->len || first->event_count != second->event_count) {
        return false;
    }
    if (first->last_rc != second->last_rc || first->close_code != second->close_code) {
        return false;
    }
    return first->len == 0u || memcmp(first->data, second->data, first->len) == 0;
}
