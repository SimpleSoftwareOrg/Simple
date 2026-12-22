#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/e2e/desk/desk_scene.h"
#include "tools/e2e/desk/kit/desk_scene_kit.h"

static char desk_scene_fuzz_room[4096];
static char desk_scene_fuzz_out[256];
static char desk_scene_fuzz_key[256];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t first;
    core_buf_t second;
    size_t copy_len = size > sizeof desk_scene_fuzz_room ? sizeof desk_scene_fuzz_room : size;
    core_str_t body = {desk_scene_fuzz_room, copy_len};
    if (copy_len > 0u) memcpy(desk_scene_fuzz_room, data, copy_len);
    if (!core_buf_init(&first, desk_scene_fuzz_out, sizeof desk_scene_fuzz_out)) return 0;
    if (!core_buf_init(&second, desk_scene_fuzz_key, sizeof desk_scene_fuzz_key)) return 0;
    (void)desk_scene_extract_key_run(body, 0u, &first);
    (void)desk_scene_extract_key_run(body, 1u, &first);
    (void)desk_scene_extract_json_string(body, "result", &second);
    (void)desk_scene_build_renew_reply(body, &second);
    return 0;
}
