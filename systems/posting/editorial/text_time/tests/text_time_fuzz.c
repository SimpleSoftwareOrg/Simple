#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/text_time/text_time.h"

enum { TEXT_TIME_FUZZ_ROOM = 256, TEXT_TIME_FUZZ_HEAD = 12 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static post_local_date date_of(const uint8_t *data) {
    return (post_local_date){.year = 2026, .month = data[0] % 13u, .day = data[1] % 32u, .hour = data[2] % 24u,
                             .minute = data[3] % 60u};
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char room[TEXT_TIME_FUZZ_ROOM];
    text_time_out out = {.text = room, .cap = sizeof room};
    text_time_move move;
    core_str_t text;
    if (size < TEXT_TIME_FUZZ_HEAD) return 0;
    move = (text_time_move){.before = date_of(data), .after = date_of(data + 4)};
    text = (core_str_t){(const char *)data + TEXT_TIME_FUZZ_HEAD, size - TEXT_TIME_FUZZ_HEAD};
    if (text_time_apply(text, &move, &out) && out.clocks + out.dates == 0) __builtin_trap();
    if (out.used > sizeof room) __builtin_trap();
    if (!out.overflow && out.clocks + out.dates == 0 && (out.used != text.len || memcmp(room, text.ptr, text.len) != 0)) __builtin_trap();
    return 0;
}
