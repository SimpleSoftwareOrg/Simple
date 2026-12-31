#include "lib/fmt/wsframe/tests/wsframe_kit.h"

#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"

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
    core_store_le64(encoded, value);
    trace_put(trace, encoded, sizeof encoded);
}

static size_t write_masked_head_ext(uint8_t first_byte, size_t len, uint8_t *out, size_t out_cap) {
    if (len <= 65535u && out_cap >= 4u) {
        out[0] = first_byte;
        out[1] = 0xFEu;
        core_store_be16(out + 2u, core_at_most_u16(len, UINT16_MAX));
        return 4u;
    }
    if (len > 65535u && out_cap >= 10u) {
        out[0] = first_byte;
        out[1] = 0xFFu;
        core_store_be64(out + 2u, (uint64_t)len);
        return 10u;
    }
    return 0u;
}

static size_t write_masked_head(uint8_t first_byte, size_t len, uint8_t *out, size_t out_cap) {
    if (len <= 125u && out_cap >= 2u) {
        out[0] = first_byte;
        out[1] = core_at_most_u8(0x80u | len, UINT8_MAX);
        return 2u;
    }
    return write_masked_head_ext(first_byte, len, out, out_cap);
}

size_t wsframe_kit_pack(wsframe_frame_spec spec, uint8_t *out, size_t out_cap) {
    size_t head_len = write_masked_head(spec.first_byte, spec.len, out, out_cap);
    if (head_len == 0u || out_cap - head_len < 4u + spec.len) {
        return 0u;
    }
    memcpy(out + head_len, spec.mask, 4u);
    for (size_t index = 0u; index < spec.len; index++) {
        out[head_len + 4u + index] = (spec.payload[index] ^ spec.mask[index & 3u]) & UINT8_MAX;
    }
    return head_len + 4u + spec.len;
}

size_t wsframe_kit_pack_text(const uint8_t *payload, size_t len, uint8_t *out, size_t out_cap) {
    wsframe_frame_spec spec = {.first_byte = 0x81u, .mask = {0x37u, 0xFAu, 0x21u, 0x3Du}, .payload = payload, .len = len};
    return wsframe_kit_pack(spec, out, out_cap);
}

void wsframe_kit_record(wsframe_kit_trace *trace, const wsframe_event *event) {
    uint8_t header[4];
    header[0] = core_at_most_u8(event->kind, UINT8_MAX);
    header[1] = event->has_close_code ? 1u : 0u;
    core_store_be16(header + 2u, event->close_code);
    trace_put(trace, header, sizeof header);
    trace_put_u64(trace, (uint64_t)event->payload.len);
    trace_put(trace, event->payload.ptr, event->payload.len);
    trace->event_count++;
}

static void pump_piece(wsframe_reader *reader, wsframe_bytes piece, wsframe_kit_trace *trace) {
    wsframe_event event;
    wsframe_read_rc result;
    for (;;) {
        result = wsframe_read(reader, &piece, &event);
        if (result == WSFRAME_READ_NEED_MORE) {
            trace->last_rc = result;
            return;
        }
        if (result == WSFRAME_READ_EVENT) {
            wsframe_kit_record(trace, &event);
            continue;
        }
        trace->last_rc = result;
        trace->close_code = event.close_code;
        return;
    }
}

void wsframe_kit_run_step(wsframe_reader *reader, wsframe_bytes input, size_t step, wsframe_kit_trace *trace) {
    size_t offset = 0u;
    size_t chunk = step == 0u ? input.len : step;
    memset(trace, 0, sizeof *trace);
    if (input.len == 0u) {
        pump_piece(reader, input, trace);
        return;
    }
    while (offset < input.len) {
        size_t take = input.len - offset < chunk ? input.len - offset : chunk;
        wsframe_bytes piece = {.ptr = input.ptr + offset, .len = take};
        offset += take;
        pump_piece(reader, piece, trace);
        if (trace->last_rc != WSFRAME_READ_NEED_MORE) {
            return;
        }
    }
}

void wsframe_kit_run_split(wsframe_reader *reader, wsframe_bytes input, size_t split_at, wsframe_kit_trace *trace) {
    wsframe_bytes first = {.ptr = split_at == 0u ? NULL : input.ptr, .len = split_at};
    wsframe_bytes second = {.ptr = split_at == input.len ? NULL : input.ptr + split_at, .len = input.len - split_at};
    memset(trace, 0, sizeof *trace);
    pump_piece(reader, first, trace);
    if (trace->last_rc == WSFRAME_READ_NEED_MORE) {
        pump_piece(reader, second, trace);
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
