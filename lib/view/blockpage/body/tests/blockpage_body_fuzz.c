#include <stdlib.h>

#include "lib/view/blockpage/body/blockpage_body.h"

enum { BODY_FUZZ_ARENA = 262144, BODY_FUZZ_BUF = 65536, BODY_FUZZ_MEMBERS = 8, BODY_FUZZ_NAME = 32, BODY_FUZZ_LIMIT = 8192 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char arena_bytes[BODY_FUZZ_ARENA];
    static char parts_bytes[BODY_FUZZ_BUF];
    static char data_bytes[BODY_FUZZ_BUF];
    static screenframe_member members[BODY_FUZZ_MEMBERS];
    core_arena_t arena;
    core_buf_t parts_buf;
    core_buf_t data_buf;
    core_buf_t kept_buf;
    if (size < 2 || size > BODY_FUZZ_LIMIT) return 0;
    size_t split = (size_t)data[0] * (size - 1) / 256;
    blockpage_body_in body = {.parts = {.ptr = (const char *)data + 1, .len = split},
                              .data = {.ptr = (const char *)data + 1 + split, .len = size - 1 - split},
                              .foot = (data[0] & 1) != 0};
    if (!core_arena_init(&arena, arena_bytes, sizeof arena_bytes)) abort();
    if (!core_buf_init(&parts_buf, parts_bytes, sizeof parts_bytes)) abort();
    if (!core_buf_init(&data_buf, data_bytes, sizeof data_bytes)) abort();
    if (!core_buf_init(&kept_buf, data_bytes, 0)) abort();
    blockpage_body_out out = {.arena = &arena, .parts = &parts_buf, .data = &data_buf, .kept_data = &kept_buf,
                              .data_bytes = data_bytes, .members = members, .members_max = BODY_FUZZ_MEMBERS, .name_max = BODY_FUZZ_NAME};
    (void)blockpage_body_check(&body, &out);
    return 0;
}
