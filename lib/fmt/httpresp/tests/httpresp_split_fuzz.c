#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/fmt/httpresp/httpresp.h"

enum {
    HTTPRESP_SPLIT_RESPONSE_MAX = 65536,
    HTTPRESP_SPLIT_EVENT_MAX = 135168,
    HTTPRESP_SPLIT_BODY_MAX = 65536,
    HTTPRESP_SPLIT_CONTROL_MAX = 16
};

typedef struct httpresp_split_plan {
    const uint8_t *control;
    size_t control_count;
    const char *response;
    size_t response_len;
} httpresp_split_plan;

typedef struct httpresp_split_trace {
    unsigned char events[HTTPRESP_SPLIT_EVENT_MAX];
    unsigned char body[HTTPRESP_SPLIT_BODY_MAX];
    size_t event_len;
    size_t body_len;
    bool overflow;
} httpresp_split_trace;

typedef struct httpresp_split_run {
    http_parser_t *parser;
    httpresp_split_trace *trace;
    const char *response_bytes;
    size_t response_size;
    const char *piece_bytes;
    size_t piece_size;
    size_t piece_before;
    size_t piece_left;
    size_t piece_count;
    uint64_t declared_length;
    uint64_t calls;
    http_status_t pump_status;
    http_status_t final_status;
    bool have_length;
    bool saw_end;
} httpresp_split_run;

static http_parser_t httpresp_split_whole_parser;
static http_parser_t httpresp_split_piece_parser;
static httpresp_split_trace httpresp_split_whole_trace;
static httpresp_split_trace httpresp_split_piece_trace;
static bool httpresp_split_seeded;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void httpresp_split_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool httpresp_split_inside(const char *bytes, size_t len, const char *ptr, size_t remaining) {
    if (ptr == NULL) {
        return remaining == 0;
    }
    if (bytes == NULL) {
        return false;
    }
    if (ptr < bytes || ptr > bytes + len) {
        return false;
    }
    return remaining <= (size_t)(bytes + len - ptr);
}

static void httpresp_split_clear_trace(httpresp_split_trace *trace) {
    trace->event_len = 0;
    trace->body_len = 0;
    trace->overflow = false;
}

static void httpresp_split_put(httpresp_split_trace *trace, const void *bytes, size_t len) {
    if (len == 0 || trace->overflow) {
        return;
    }
    if (len > sizeof trace->events - trace->event_len) {
        trace->overflow = true;
        return;
    }
    memcpy(trace->events + trace->event_len, bytes, len);
    trace->event_len += len;
}

static void httpresp_split_put_byte(httpresp_split_trace *trace, uint8_t value) {
    httpresp_split_put(trace, &value, 1);
}

static void httpresp_split_put_u64(httpresp_split_trace *trace, uint64_t value) {
    unsigned char encoded[8];
    size_t index;
    for (index = 0; index < sizeof encoded; index++) {
        encoded[index] = (unsigned char)(value & 255u);
        value >>= 8;
    }
    httpresp_split_put(trace, encoded, sizeof encoded);
}

static void httpresp_split_put_slice(httpresp_split_trace *trace, core_str_t slice) {
    httpresp_split_put_u64(trace, (uint64_t)slice.len);
    httpresp_split_put(trace, slice.ptr, slice.len);
}

static void httpresp_split_append_body(httpresp_split_run *run, core_str_t data) {
    httpresp_split_trace *trace = run->trace;
    httpresp_split_require(data.len > 0);
    httpresp_split_require(trace->body_len <= run->response_size);
    httpresp_split_require(data.len <= run->response_size - trace->body_len);
    if (trace->overflow || data.len > sizeof trace->body - trace->body_len) {
        trace->overflow = true;
        return;
    }
    memcpy(trace->body + trace->body_len, data.ptr, data.len);
    trace->body_len += data.len;
    if (run->have_length) {
        httpresp_split_require((uint64_t)trace->body_len <= run->declared_length);
    }
}

static void httpresp_split_record_status(httpresp_split_trace *trace, const http_event_t *event) {
    httpresp_split_put_u64(trace, (uint64_t)event->status);
    httpresp_split_put_u64(trace, (uint64_t)event->minor);
    httpresp_split_put_slice(trace, event->reason);
}

static void httpresp_split_record_header(httpresp_split_trace *trace, const http_event_t *event) {
    httpresp_split_put_slice(trace, event->name);
    httpresp_split_put_slice(trace, event->value);
}

static void httpresp_split_record_headers_end(httpresp_split_run *run, const http_event_t *event) {
    httpresp_split_trace *trace = run->trace;
    httpresp_split_put_u64(trace, (uint64_t)event->framing);
    httpresp_split_put_u64(trace, event->content_length);
    if (event->framing == HTTP_FRAMING_LENGTH) {
        run->have_length = true;
        run->declared_length = event->content_length;
    }
}

static void httpresp_split_record_end(httpresp_split_run *run) {
    httpresp_split_require(!run->saw_end);
    run->saw_end = true;
}

static void httpresp_split_record_event(httpresp_split_run *run, const http_event_t *event) {
    httpresp_split_trace *trace = run->trace;
    if (event->kind == HTTP_EV_BODY) {
        httpresp_split_require(event->data.len > 0);
        httpresp_split_require(httpresp_split_inside(run->piece_bytes, run->piece_size, event->data.ptr,
                                                     event->data.len));
        httpresp_split_append_body(run, event->data);
        return;
    }
    httpresp_split_put_byte(trace, (uint8_t)event->kind);
    if (event->kind == HTTP_EV_STATUS) {
        httpresp_split_record_status(trace, event);
        return;
    }
    if (event->kind == HTTP_EV_HEADER || event->kind == HTTP_EV_TRAILER) {
        httpresp_split_record_header(trace, event);
        return;
    }
    if (event->kind == HTTP_EV_HEADERS_END) {
        httpresp_split_record_headers_end(run, event);
        return;
    }
    httpresp_split_require(event->kind == HTTP_EV_END);
    httpresp_split_record_end(run);
}

static void httpresp_split_count_call(httpresp_split_run *run) {
    uint64_t limit = (uint64_t)run->response_size + 4u * (uint64_t)run->piece_count + 8u;
    run->calls++;
    httpresp_split_require(run->calls <= limit);
}

static http_status_t httpresp_split_pump_piece(httpresp_split_run *run, const char *bytes, size_t len) {
    core_str_t piece = {len == 0 ? NULL : bytes, len};
    for (;;) {
        http_event_t event;
        http_status_t status;
        size_t before_len = piece.len;
        run->piece_bytes = bytes;
        run->piece_size = len;
        run->piece_before = before_len;
        httpresp_split_count_call(run);
        status = http_parser_next(run->parser, &piece, &event);
        run->piece_left = piece.len;
        httpresp_split_require(httpresp_split_inside(bytes, len, piece.ptr, piece.len));
        if (status != HTTP_OK) {
            httpresp_split_require(event.kind == HTTP_EV_NONE);
            return status;
        }
        if (event.kind == HTTP_EV_NONE) {
            httpresp_split_require(piece.len == 0);
            return HTTP_OK;
        }
        if (event.kind != HTTP_EV_END) {
            httpresp_split_require(run->piece_left < run->piece_before);
        }
        httpresp_split_record_event(run, &event);
    }
}

static void httpresp_split_start(httpresp_split_run *run, http_parser_t *parser,
                                 httpresp_split_trace *trace, const httpresp_split_plan *plan) {
    memset(run, 0, sizeof *run);
    httpresp_split_clear_trace(trace);
    run->parser = parser;
    run->trace = trace;
    run->response_bytes = plan->response;
    run->response_size = plan->response_len;
    run->piece_count = 1;
    httpresp_split_require(http_parser_init(parser));
}

static void httpresp_split_finish(httpresp_split_run *run) {
    http_event_t event;
    http_status_t eof_status;
    httpresp_split_count_call(run);
    eof_status = http_parser_eof(run->parser, &event);
    if (run->pump_status != HTTP_OK) {
        httpresp_split_require(eof_status == run->pump_status);
        httpresp_split_require(event.kind == HTTP_EV_NONE);
        run->final_status = run->pump_status;
        return;
    }
    if (eof_status == HTTP_OK) {
        httpresp_split_require(event.kind == HTTP_EV_END || event.kind == HTTP_EV_NONE);
        if (event.kind == HTTP_EV_END) {
            httpresp_split_record_event(run, &event);
        }
        httpresp_split_require(run->saw_end);
        run->final_status = HTTP_OK;
        if (run->have_length) {
            httpresp_split_require((uint64_t)run->trace->body_len == run->declared_length);
        }
        return;
    }
    httpresp_split_require(eof_status == HTTP_E_TRUNCATED);
    httpresp_split_require(event.kind == HTTP_EV_NONE);
    httpresp_split_require(!run->saw_end);
    run->final_status = eof_status;
}

static void httpresp_split_make_plan(const uint8_t *data, size_t size, httpresp_split_plan *plan) {
    size_t control_count = 0;
    size_t available = 0;
    size_t offset = 0;
    if (size > 0) {
        available = (size - 1) / 2;
        control_count = (size_t)(data[0] % (HTTPRESP_SPLIT_CONTROL_MAX + 1));
        if (control_count > available) {
            control_count = available;
        }
        offset = 1 + 2 * control_count;
    }
    plan->control = data;
    plan->control_count = control_count;
    plan->response = (size == 0) ? NULL : (const char *)data + offset;
    plan->response_len = size - offset;
    if (plan->response_len > HTTPRESP_SPLIT_RESPONSE_MAX) {
        plan->response_len = HTTPRESP_SPLIT_RESPONSE_MAX;
    }
}

static void httpresp_split_run_whole(httpresp_split_run *run, const httpresp_split_plan *plan) {
    httpresp_split_start(run, &httpresp_split_whole_parser, &httpresp_split_whole_trace, plan);
    run->piece_count = 1;
    run->pump_status = httpresp_split_pump_piece(run, plan->response, plan->response_len);
    httpresp_split_finish(run);
}

static size_t httpresp_split_piece_len(const httpresp_split_plan *plan, size_t index) {
    size_t low = plan->control[1 + 2 * index];
    size_t high = plan->control[2 + 2 * index];
    return low | (high << 8);
}

static const char *httpresp_split_piece_at(const httpresp_split_plan *plan, size_t offset) {
    if (plan->response == NULL) {
        return NULL;
    }
    return plan->response + offset;
}

static void httpresp_split_run_pieces(httpresp_split_run *run, const httpresp_split_plan *plan) {
    size_t offset = 0;
    size_t index;
    httpresp_split_start(run, &httpresp_split_piece_parser, &httpresp_split_piece_trace, plan);
    run->piece_count = plan->control_count + 1;
    for (index = 0; index < plan->control_count; index++) {
        size_t take = httpresp_split_piece_len(plan, index);
        if (take > plan->response_len - offset) {
            take = plan->response_len - offset;
        }
        run->pump_status = httpresp_split_pump_piece(run, httpresp_split_piece_at(plan, offset), take);
        offset += take;
        if (run->pump_status != HTTP_OK) {
            break;
        }
    }
    if (run->pump_status == HTTP_OK) {
        run->pump_status = httpresp_split_pump_piece(run, httpresp_split_piece_at(plan, offset),
                                                     plan->response_len - offset);
    }
    httpresp_split_finish(run);
}

static bool httpresp_split_traces_equal(const httpresp_split_trace *first,
                                        const httpresp_split_trace *second) {
    if (first->event_len != second->event_len || first->body_len != second->body_len) {
        return false;
    }
    if (memcmp(first->events, second->events, first->event_len) != 0) {
        return false;
    }
    return memcmp(first->body, second->body, second->body_len) == 0;
}

static void httpresp_split_check(const uint8_t *data, size_t size) {
    httpresp_split_plan plan;
    httpresp_split_run whole_run;
    httpresp_split_run piece_run;
    httpresp_split_make_plan(data, size, &plan);
    httpresp_split_run_whole(&whole_run, &plan);
    httpresp_split_run_pieces(&piece_run, &plan);
    httpresp_split_require(!httpresp_split_whole_trace.overflow);
    httpresp_split_require(!httpresp_split_piece_trace.overflow);
    httpresp_split_require(httpresp_split_traces_equal(&httpresp_split_whole_trace, &httpresp_split_piece_trace));
    httpresp_split_require(whole_run.final_status == piece_run.final_status);
}

static void httpresp_split_seed_samples(void) {
    static const struct {
        const char *bytes;
        size_t len;
    } samples[] = {
        {"\x00" "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello", sizeof "\x00" "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello" - 1},
        {"\x02\x03\x00\x02\x00" "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
            "5\r\nhello\r\n6\r\n world\r\n0\r\nX: y\r\n\r\n",
         sizeof "\x02\x03\x00\x02\x00" "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
            "5\r\nhello\r\n6\r\n world\r\n0\r\nX: y\r\n\r\n" - 1},
        {"\x01\x01\x00" "HTTP/1.0 200 OK\r\nServer: s\r\n\r\nclose body",
         sizeof "\x01\x01\x00" "HTTP/1.0 200 OK\r\nServer: s\r\n\r\nclose body" - 1}
    };
    size_t index;
    for (index = 0; index < sizeof samples / sizeof samples[0]; index++) {
        httpresp_split_check((const uint8_t *)samples[index].bytes, samples[index].len);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!httpresp_split_seeded) {
        httpresp_split_seed_samples();
        httpresp_split_seeded = true;
    }
    httpresp_split_check(data, size);
    return 0;
}
