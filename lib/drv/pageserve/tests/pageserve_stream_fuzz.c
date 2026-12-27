#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/pageserve/tests/pageserve_kit.h"

enum { PAGE_SHAPES = 6, PAGE_TEXT = 1200, PAGE_ROUNDS = 64, PAGE_CHUNK = 48, PAGE_SPAN = 250, PAGE_LONG_MS = 61000, PAGE_REUSE = 64 };

typedef struct pageserve_stream {
    unsigned char bytes[PAGESERVE_KIT_GIVEN];
    size_t len;
    size_t sent;
    size_t chunk;
    bool signed_in;
} pageserve_stream;

static pageserve_stream stream;
static char tail_text[PAGE_TEXT + 64];
static uint32_t runs_left;
static uint32_t press_begins;
static uint32_t press_steps;
static uint32_t press_drops;

static bool pageserve_stream_press_begin(void *context, const pageserve_press *press) {
    (void)context;
    (void)press;
    press_begins++;
    return true;
}

static pageserve_step pageserve_stream_press_step(void *context, const pageserve_press_handle *handle, pageserve_press_answer *answer) {
    (void)context;
    press_steps++;
    answer->handle = *handle;
    core_buf_put_str(answer->text, core_str_from_cstr("{\"outcome\":\"ok\"}"));
    return PAGESERVE_DONE;
}

static void pageserve_stream_press_drop(void *context, const pageserve_press_handle *handle) {
    (void)handle;
    (void)context;
    press_drops++;
}

static void pageserve_stream_require(bool holds) {
    if (!holds) abort();
}

static void pageserve_stream_tail(const char *front, const uint8_t *data, size_t size) {
    size_t start = strlen(front);
    size_t count = size < PAGE_TEXT ? size : PAGE_TEXT;
    memset(tail_text, 0, sizeof tail_text);
    memcpy(tail_text, front, start);
    for (size_t index = 0; index < count; index++) tail_text[start + index] = (char)(data[index] == 0 ? '0' : data[index]);
}

static pageserve_kit_ask pageserve_stream_ask(uint8_t shape, const uint8_t *data, size_t size) {
    static const char *const fronts[PAGE_SHAPES] = {"", "/", "/look?at=/&wide=412&line=38&", "/look?at=/", "", "/press"};
    pageserve_kit_ask ask = pageserve_kit_get("/look?at=/&wide=412&line=38");
    pageserve_stream_tail(shape == 5 ? "" : fronts[shape], data, size);
    if (shape == 5) {
        ask.method = "POST";
        ask.target = "/press";
        ask.origin = pageserve_kit_origin;
        ask.extra = "Content-Type: application/json\r\nContent-Length: 40\r\n";
    } else if (shape == 4) {
        ask.extra = tail_text;
    } else {
        ask.target = tail_text;
    }
    return ask;
}

static void pageserve_stream_prepare(const uint8_t *data, size_t size) {
    static char text[PAGESERVE_KIT_GIVEN];
    uint8_t shape = size == 0 ? 0 : data[0] % PAGE_SHAPES;
    memset(&stream, 0, sizeof stream);
    stream.chunk = size < 2 ? PAGE_CHUNK : PAGE_CHUNK + (size_t)data[1] * PAGE_SPAN / 16u;
    if (size < 3) return;
    if (shape != 0) {
        pageserve_kit_ask ask = pageserve_stream_ask(shape, data + 2, size - 2u);
        stream.len = pageserve_kit_write_ask(&ask, text, sizeof text);
        memcpy(stream.bytes, text, stream.len);
        if (shape == 5 && stream.len + 40u < sizeof stream.bytes) {
            memcpy(stream.bytes + stream.len, tail_text, 40u);
            stream.len += 40u;
        }
        stream.signed_in = true;
        return;
    }
    stream.len = size - 2u < sizeof stream.bytes ? size - 2u : sizeof stream.bytes;
    memcpy(stream.bytes, data + 2, stream.len);
}

static void pageserve_stream_run(pageserve_kit_client *client) {
    for (uint32_t step = 0; step < PAGE_ROUNDS && !client->closed; step++) {
        size_t left = stream.len - stream.sent;
        size_t give = left < stream.chunk ? left : stream.chunk;
        pageserve_stream_require(pageserve_kit_feed(client, stream.bytes + stream.sent, give));
        stream.sent += give;
        pageserve_kit_turns(1);
        if (left == 0) break;
    }
}

static void pageserve_stream_check_counts(void) {
    pageserve_stream_require(pageserve_kit_asked.begins == 0 || stream.signed_in);
    pageserve_stream_require(press_begins == 0 || stream.signed_in);
    pageserve_stream_require(press_steps == press_begins && press_drops == 0);
    pageserve_stream_require(pageserve_kit_asked.steps == 2 * pageserve_kit_asked.begins && pageserve_kit_asked.drops == 0);
}

static void pageserve_stream_check(const pageserve_kit_client *client) {
    uint32_t status = pageserve_kit_status(client);
    pageserve_stream_require(client->out_len == 0 || status == 200 || (status >= 400 && status <= 431) || status == 503);
    pageserve_stream_require(status != 200 || stream.signed_in);
    pageserve_stream_check_counts();
    if (client->out_len > 0 && status != 200) pageserve_stream_require(pageserve_kit_body_is(client, "{}"));
    if (client->out_len > 0) pageserve_stream_require(pageserve_kit_says(client, "\r\nConnection: close\r\n\r\n"));
}

static void pageserve_stream_start(void) {
    if (runs_left == 0) {
        pageserve_stream_require(pageserve_kit_start());
        pageserve_kit_driver.config.presses = (pageserve_presses){.begin = pageserve_stream_press_begin,
                                                                  .step = pageserve_stream_press_step,
                                                                  .drop = pageserve_stream_press_drop};
        runs_left = PAGE_REUSE;
    }
    press_begins = 0;
    press_steps = 0;
    press_drops = 0;
    pageserve_kit_asks_reset();
    pageserve_kit_lines_reset();
    pageserve_kit_asked.steps_needed = 2;
    runs_left--;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    pageserve_kit_client *client;
    pageserve_stream_start();
    pageserve_stream_prepare(data, size);
    client = pageserve_kit_connect("", 0);
    pageserve_stream_require(client != NULL);
    pageserve_stream_run(client);
    pageserve_kit_turns(3);
    pageserve_kit_wait(PAGE_LONG_MS);
    pageserve_kit_turns(2);
    pageserve_stream_require(client->closed);
    pageserve_stream_require(pageserve_kit_slots_clean());
    pageserve_stream_check(client);
    return 0;
}
