#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/keyserve/tests/keyserve_kit.h"

enum { STREAM_SHAPES = 5, STREAM_TEXT = 1200, STREAM_STEPS = 64, STREAM_MIN_CHUNK = 48, STREAM_SPAN = 250, STREAM_LONG_MS = 31000, STREAM_REUSE = 16 };

typedef struct keyserve_stream {
    unsigned char bytes[KEYSERVE_KIT_GIVEN];
    size_t len;
    size_t sent;
    size_t chunk;
    bool signed_in;
} keyserve_stream;

static keyserve_stream stream;
static char tail_text[STREAM_TEXT];
static uint32_t runs_left;

static void keyserve_stream_require(bool holds) {
    if (!holds) abort();
}

static bool keyserve_stream_plain(const uint8_t *data, size_t size) {
    size_t count = size < sizeof tail_text - 1u ? size : sizeof tail_text - 1u;
    memset(tail_text, 0, sizeof tail_text);
    for (size_t index = 0; index < count; index++) tail_text[index] = (char)(data[index] == 0 ? '0' : data[index]);
    return count > 0;
}

static keyserve_kit_ask keyserve_stream_ask(uint8_t shape) {
    keyserve_kit_ask ask = keyserve_kit_put("/keys/1/0", tail_text);
    if (shape == 2) {
        ask.target = tail_text;
        ask.body = "alpha-first-value-0123456789";
    }
    if (shape == 3) {
        ask.extra = tail_text;
        ask.body = "alpha-first-value-0123456789";
    }
    if (shape == 4) ask.length = "28";
    return ask;
}

static void keyserve_stream_prepare(const uint8_t *data, size_t size) {
    uint8_t shape = size == 0 ? 0 : data[0] % STREAM_SHAPES;
    memset(&stream, 0, sizeof stream);
    stream.chunk = size < 2 ? STREAM_MIN_CHUNK : STREAM_MIN_CHUNK + (size_t)data[1] * STREAM_SPAN / 16u;
    if (size < 3) return;
    if (shape != 0 && keyserve_stream_plain(data + 2, size - 2u)) {
        static char text[KEYSERVE_KIT_GIVEN];
        keyserve_kit_ask ask = keyserve_stream_ask(shape);
        stream.len = keyserve_kit_write_ask(&ask, text, sizeof text);
        memcpy(stream.bytes, text, stream.len);
        stream.signed_in = true;
        return;
    }
    stream.len = size - 2u < sizeof stream.bytes ? size - 2u : sizeof stream.bytes;
    memcpy(stream.bytes, data + 2, stream.len);
}

static void keyserve_stream_run(keyserve_kit_client *client) {
    for (uint32_t step = 0; step < STREAM_STEPS && !client->closed; step++) {
        size_t left = stream.len - stream.sent;
        size_t give = left < stream.chunk ? left : stream.chunk;
        keyserve_stream_require(keyserve_kit_feed(client, stream.bytes + stream.sent, give));
        stream.sent += give;
        keyserve_stream_require(keyserve_kit_settle(1));
        if (left == 0) break;
    }
    keyserve_stream_require(keyserve_kit_slots_clean());
}

static void keyserve_stream_check(const keyserve_kit_client *client) {
    uint32_t status = keyserve_kit_status(client);
    bool changed = keyserve_kit_store.keys.book.changes != 0;
    keyserve_stream_require(client->out_len == 0 || status == 200 || (status >= 400 && status <= 431) || status == 503);
    keyserve_stream_require(status != 200 || stream.signed_in);
    keyserve_stream_require(!changed || (stream.signed_in && status == 200));
    keyserve_stream_require(keyserve_kit_book.count == keyserve_kit_store.keys.book.changes);
    if (client->out_len > 0 && status != 200) {
        keyserve_stream_require(core_str_eq(keyserve_kit_body(client), core_str_from_cstr("{}")));
    }
}

static void keyserve_stream_start(void) {
    if (runs_left == 0 || keyserve_kit_store.keys.book.changes != 0) {
        keyserve_stream_require(keyserve_kit_start());
        runs_left = STREAM_REUSE;
    }
    runs_left--;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    keyserve_kit_client *client;
    keyserve_stream_start();
    keyserve_stream_prepare(data, size);
    client = keyserve_kit_connect("", 0);
    keyserve_stream_require(client != NULL);
    keyserve_stream_run(client);
    keyserve_kit_wait(STREAM_LONG_MS);
    keyserve_stream_require(keyserve_kit_settle(2));
    keyserve_stream_require(client->closed);
    for (size_t index = 0; index < KEYSERVE_CONNECTIONS; index++) {
        keyserve_stream_require(keyserve_kit_driver.slots[index].phase == KEYSERVE_FREE);
    }
    keyserve_stream_require(keyserve_kit_slots_clean());
    keyserve_stream_check(client);
    return 0;
}
