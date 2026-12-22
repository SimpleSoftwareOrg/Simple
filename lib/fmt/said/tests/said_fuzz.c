#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/said/said.h"

static char room[SAID_BYTES_MAX + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void write_again(said_text said, core_str_t stored) {
    said_command command;
    core_str_t text;
    core_buf_t into;
    (void)core_buf_init(&into, room, sizeof room);
    said_put_facts(&into, &said.facts, said.message.ptr);
    while (said_next(&said, &command, &text)) said_put_command(&into, &command, text.ptr);
    require(core_str_eq(core_buf_str(&into), stored));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t stored = {(const char *)data, size};
    said_list_head head;
    said_text said;
    if (said_list_open(stored, &head)) require(head.chunks <= SAID_CHUNKS_MAX);
    if (said_open(stored, &said)) write_again(said, stored);
    return 0;
}
