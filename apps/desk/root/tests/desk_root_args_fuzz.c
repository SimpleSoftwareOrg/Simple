#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/desk/root/desk_root.h"

static char desk_args_fuzz_store[512];
static char *desk_args_fuzz_words[20];
static char desk_args_fuzz_why[128];
static desk_root_settings desk_args_fuzz_settings;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    int32_t count = 1;
    core_buf_t why;
    size_t copy_len = size > sizeof desk_args_fuzz_store - 1u ? sizeof desk_args_fuzz_store - 1u : size;
    size_t pos = 0u;
    memset(desk_args_fuzz_store, 0, sizeof desk_args_fuzz_store);
    if (copy_len > 0u) memcpy(desk_args_fuzz_store, data, copy_len);
    desk_args_fuzz_words[0] = "desk_worker";
    while (pos < copy_len && count < 20) {
        desk_args_fuzz_words[count++] = desk_args_fuzz_store + pos;
        while (pos < copy_len && desk_args_fuzz_store[pos] != '\0') pos++;
        pos++;
    }
    (void)core_buf_init(&why, desk_args_fuzz_why, sizeof desk_args_fuzz_why);
    (void)desk_root_parse_args(count, desk_args_fuzz_words, &desk_args_fuzz_settings, &why);
    return 0;
}
