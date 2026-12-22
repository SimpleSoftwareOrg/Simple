#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/factory/said/said_work.h"

enum { HEAD_BYTES = 2, INPUT_MOST = 65536, STEP_MOST = 61 };

static const char fake[] = "fake-key";
static said_work work;
static char room[SAID_BYTES_MAX + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool has_key(core_str_t text) {
    for (size_t index = 0; index + sizeof fake - 1u <= text.len; index++) {
        if (memcmp(text.ptr + index, fake, sizeof fake - 1u) == 0) return true;
    }
    return false;
}

static void check_out(core_str_t stored) {
    said_text said;
    said_command command;
    core_str_t text;
    require(said_open(stored, &said) && !has_key(said.message));
    while (said_next(&said, &command, &text)) require(!has_key(text));
    require(said.rest.len == 0u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static scan_key key;
    said_list_head head = {.mark = said_list_mark};
    core_buf_t text;
    size_t step;
    if (size < HEAD_BYTES || size > INPUT_MOST) return 0;
    head.whole = data[0] & 1u;
    head.ended = data[0] >> 1u & 1u;
    step = 1u + data[1] % STEP_MOST;
    require(scan_key_take((const unsigned char *)fake, sizeof fake - 1u, &key));
    said_begin(&work, &key, &head);
    for (size_t from = HEAD_BYTES; from < size; from += step) {
        said_feed(&work, (const char *)data + from, size - from < step ? size - from : step);
    }
    (void)core_buf_init(&text, room, sizeof room);
    require(said_finish(&work, &text));
    check_out(core_buf_str(&text));
    return 0;
}
