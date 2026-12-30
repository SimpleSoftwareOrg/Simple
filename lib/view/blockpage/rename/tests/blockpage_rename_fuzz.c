#include <stdlib.h>

#include "lib/base/core/arena.h"
#include "lib/view/blockpage/rename/blockpage_rename.h"

enum { RENAME_FUZZ_ARENA = 65536, RENAME_FUZZ_OUT = 16384, RENAME_FUZZ_TEXT = 16384, RENAME_FUZZ_LIMIT = 4096 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char arena_bytes[RENAME_FUZZ_ARENA];
    static char out_bytes[RENAME_FUZZ_OUT];
    static char text_bytes[RENAME_FUZZ_TEXT];
    static blockpage_rename rename;
    core_arena_t arena;
    core_buf_t out;
    core_buf_t text;
    if (size < 2 || size > RENAME_FUZZ_LIMIT) return 0;
    size_t key_len = data[0] % 16;
    if (key_len + 1 > size) return 0;
    core_str_t key = {.ptr = (const char *)data + 1, .len = key_len};
    core_str_t input = {.ptr = (const char *)data + 1 + key_len, .len = size - 1 - key_len};
    if (!core_arena_init(&arena, arena_bytes, sizeof arena_bytes)) abort();
    if (!core_buf_init(&out, out_bytes, sizeof out_bytes)) abort();
    if (!core_buf_init(&text, text_bytes, sizeof text_bytes)) abort();
    rename = (blockpage_rename){.out = &out, .text = &text, .key = key};
    blockpage_rename_path(&rename, input);
    const json_value_t *value = NULL;
    json_limits_t limits = json_limits_default();
    limits.max_depth = 20;
    if (json_parse(&arena, input, &limits, (json_output_t){&value, NULL}) == JSON_OK) {
        if (!core_buf_init(&out, out_bytes, sizeof out_bytes)) abort();
        (void)blockpage_rename_value(&rename, value);
    }
    return 0;
}
