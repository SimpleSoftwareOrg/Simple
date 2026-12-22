#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/e2e/app/src/new_lines.h"

enum { TEXT_BYTES = 65536, SPLIT_BYTES = 262144 };

static char split_room[SPLIT_BYTES];
static char joined_room[SPLIT_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void demand(bool holds) {
    if (!holds) abort();
}

static bool holds_a_break(core_str_t text) {
    for (size_t index = 1; index < text.len; index++) {
        if (text.ptr[index - 1u] == '\n' && text.ptr[index] == ' ') return true;
    }
    return false;
}

static void split_and_join(core_str_t text) {
    core_buf_t split;
    core_buf_t joined;
    demand(core_buf_init(&split, split_room, sizeof split_room));
    demand(core_buf_init(&joined, joined_room, sizeof joined_room));
    demand(new_lines_split(text, &split) == !holds_a_break(text));
    if (holds_a_break(text)) return;
    demand(new_lines_join(core_buf_str(&split), &joined));
    demand(core_buf_len(&joined) == text.len);
    demand(text.len == 0 || memcmp(joined_room, text.ptr, text.len) == 0);
}

static void join_never_grows(core_str_t lines) {
    core_buf_t joined;
    demand(core_buf_init(&joined, joined_room, sizeof joined_room));
    demand(new_lines_join(lines, &joined));
    demand(core_buf_len(&joined) <= lines.len);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t bytes = {(const char *)data, size < TEXT_BYTES ? size : TEXT_BYTES};
    split_and_join(bytes);
    join_never_grows(bytes);
    return 0;
}
