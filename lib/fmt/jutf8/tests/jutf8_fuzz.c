#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/jutf8/jutf8.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void jutf8_fuzz_must(bool holds) {
    if (!holds) {
        __builtin_trap();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t pos = 0;
    while (pos < size) {
        size_t len = json_utf8_seq_len(data + pos, size - pos);
        if (len == 0) {
            jutf8_fuzz_must(!json_utf8_in_emoji(data, size, pos));
            pos += 1u;
            continue;
        }
        jutf8_fuzz_must(len <= size - pos && len <= 4u);
        if (json_utf8_blank(data + pos, len) != JSON_UTF8_NOT_BLANK) {
            jutf8_fuzz_must(!json_utf8_hidden(data + pos, len));
        }
        (void)json_utf8_in_emoji(data, size, pos);
        pos += len;
    }
    return 0;
}
