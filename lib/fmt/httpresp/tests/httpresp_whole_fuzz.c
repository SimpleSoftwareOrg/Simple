#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/fmt/httpresp/httpresp.h"

enum { HTTPRESP_WHOLE_CALL_SLACK = 3 };

typedef struct httpresp_whole_state {
    const char *bytes;
    size_t size;
    uint64_t body_sum;
    uint64_t declared_length;
    uint64_t calls;
    bool have_length;
    bool saw_end;
} httpresp_whole_state;

static http_parser_t httpresp_whole_parser;
static bool httpresp_whole_seeded;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void httpresp_whole_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool httpresp_whole_inside(const httpresp_whole_state *state, const char *ptr, size_t len) {
    if (ptr == NULL) {
        return len == 0;
    }
    if (state->bytes == NULL) {
        return false;
    }
    if (ptr < state->bytes || ptr > state->bytes + state->size) {
        return false;
    }
    return len <= (size_t)(state->bytes + state->size - ptr);
}

static void httpresp_whole_count_call(httpresp_whole_state *state) {
    state->calls++;
    httpresp_whole_require(state->calls <= (uint64_t)state->size + HTTPRESP_WHOLE_CALL_SLACK);
}

static void httpresp_whole_record_event(httpresp_whole_state *state, const http_event_t *event) {
    if (event->kind == HTTP_EV_BODY) {
        httpresp_whole_require(event->data.len > 0);
        httpresp_whole_require(httpresp_whole_inside(state, event->data.ptr, event->data.len));
        httpresp_whole_require(state->body_sum <= state->size);
        httpresp_whole_require(event->data.len <= state->size - state->body_sum);
        state->body_sum += event->data.len;
        return;
    }
    if (event->kind == HTTP_EV_HEADERS_END && event->framing == HTTP_FRAMING_LENGTH) {
        state->have_length = true;
        state->declared_length = event->content_length;
    }
    if (event->kind == HTTP_EV_END) {
        httpresp_whole_require(!state->saw_end);
        state->saw_end = true;
    }
}

static http_status_t httpresp_whole_pump(httpresp_whole_state *state) {
    core_str_t input = {state->bytes, state->size};
    for (;;) {
        http_event_t event;
        http_status_t status;
        httpresp_whole_count_call(state);
        status = http_parser_next(&httpresp_whole_parser, &input, &event);
        httpresp_whole_require(httpresp_whole_inside(state, input.ptr, input.len));
        if (status != HTTP_OK) {
            httpresp_whole_require(event.kind == HTTP_EV_NONE);
            return status;
        }
        if (event.kind == HTTP_EV_NONE) {
            httpresp_whole_require(input.len == 0);
            return HTTP_OK;
        }
        httpresp_whole_record_event(state, &event);
    }
}

static void httpresp_whole_check_complete(const httpresp_whole_state *state, http_status_t eof_status,
                                          const http_event_t *event) {
    if (eof_status != HTTP_OK) {
        httpresp_whole_require(eof_status == HTTP_E_TRUNCATED);
        httpresp_whole_require(event->kind == HTTP_EV_NONE);
        httpresp_whole_require(!state->saw_end);
        return;
    }
    httpresp_whole_require(event->kind == HTTP_EV_END || event->kind == HTTP_EV_NONE);
    httpresp_whole_require((event->kind == HTTP_EV_END) ? !state->saw_end : state->saw_end);
    if (state->have_length) {
        httpresp_whole_require(state->body_sum == state->declared_length);
    }
}

static void httpresp_whole_check(const uint8_t *data, size_t size) {
    httpresp_whole_state state;
    http_event_t event;
    http_status_t pump_status;
    http_status_t eof_status;
    memset(&state, 0, sizeof state);
    state.bytes = (const char *)data;
    state.size = size;
    httpresp_whole_require(http_parser_init(&httpresp_whole_parser));
    pump_status = httpresp_whole_pump(&state);
    httpresp_whole_count_call(&state);
    eof_status = http_parser_eof(&httpresp_whole_parser, &event);
    if (pump_status != HTTP_OK) {
        httpresp_whole_require(eof_status == pump_status);
        httpresp_whole_require(event.kind == HTTP_EV_NONE);
    } else {
        httpresp_whole_check_complete(&state, eof_status, &event);
    }
    if (state.have_length) {
        httpresp_whole_require(state.body_sum <= state.declared_length);
    }
}

static void httpresp_whole_seed_samples(void) {
    static const char *const samples[] = {
        "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello",
        "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n0\r\n\r\n",
        "HTTP/1.0 200 OK\r\nServer: s\r\n\r\nclose body",
        "HTTP/1.1 200 OK\r\nContent-Length: 4\r\n\r\nabcdEXTRA"
    };
    size_t index;
    for (index = 0; index < sizeof samples / sizeof samples[0]; index++) {
        httpresp_whole_check((const uint8_t *)samples[index], strlen(samples[index]));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!httpresp_whole_seeded) {
        httpresp_whole_seed_samples();
        httpresp_whole_seeded = true;
    }
    httpresp_whole_check(data, size);
    return 0;
}
