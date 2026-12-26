#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/nodeframe/tests/framekit.h"

static unsigned char fuzz_body[FRAMEKIT_BODY_BYTES];
static unsigned char fuzz_frame[NODEFRAME_MOST_BYTES];
static unsigned char fuzz_again[NODEFRAME_MOST_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void framefuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static nodeframe_rc framefuzz_read(const unsigned char *frame, uint32_t len) {
    nodeframe_body body;
    uint32_t again = 0;
    nodeframe_rc judged = nodeframe_read(frame, len, &body);
    if (judged != NODEFRAME_OK) {
        framefuzz_require(body.bytes == NULL && body.len == 0u && body.entry == 0u);
        return judged;
    }
    framefuzz_require(nodeframe_write(fuzz_again, &again, &body) == NODEFRAME_OK);
    framefuzz_require(again == len && memcmp(fuzz_again, frame, len) == 0);
    return judged;
}

static uint32_t framefuzz_good(uint8_t choice) {
    nodeframe_body body = {.bytes = fuzz_body, .entry = choice % FRAMEKIT_ENTRIES};
    uint32_t len = 0;
    body.len = choice / FRAMEKIT_ENTRIES % 2u == 0u ? framekit_least(fuzz_body, body.entry) : framekit_most(fuzz_body, body.entry);
    framefuzz_require(nodeframe_write(fuzz_frame, &len, &body) == NODEFRAME_OK);
    return len;
}

static void framefuzz_changed(const uint8_t *data, size_t size) {
    uint32_t len = framefuzz_good(data[0]);
    bool same = true;
    for (size_t place = 1; place + 2u < size; place += 3u) {
        size_t where = ((size_t)data[place] << 8 | data[place + 1u]) % len;
        fuzz_frame[where] = data[place + 2u];
    }
    (void)framefuzz_read(fuzz_frame, len);
    len = framefuzz_good(data[0]);
    for (size_t place = 1; place < size && place <= NODEFRAME_HEAD_BYTES; place++) {
        same = same && data[place] == 0u;
        fuzz_frame[place - 1u] ^= data[place];
    }
    framefuzz_require(same == (framefuzz_read(fuzz_frame, len) == NODEFRAME_OK));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size <= UINT32_MAX) {
        (void)framefuzz_read(data, (uint32_t)size);
    }
    if (size > 0u) {
        framefuzz_changed(data, size);
    }
    return 0;
}
