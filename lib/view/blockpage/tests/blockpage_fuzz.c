#include <stdlib.h>
#include <string.h>

#include "lib/view/blockpage/blockpage.h"

enum { FUZZ_ARENA = 1048576, FUZZ_LARGEST = 16384 };

static void fuzz_require(bool good) {
    if (!good) abort();
}

static void fuzz_page(core_str_t parts, core_str_t data, core_str_t route) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[FUZZ_ARENA];
    static char written[BLOCKPAGE_BUFFER_BYTES];
    static blockpage build;
    static blockpage_page page;
    core_arena_t arena;
    core_buf_t lines;
    screenframe_room room;
    page = (blockpage_page){.title = {"Page", 4}, .person = {"Ash", 3}, .route = route};
    blockpage_body body = {.parts = parts, .data = data};
    core_arena_init(&arena, bytes, sizeof bytes);
    core_buf_init(&lines, written, sizeof written);
    if (!blockpage_open(&build, &page)) page.route = core_str_from_cstr("/");
    fuzz_require(blockpage_open(&build, &page));
    if (!blockpage_finished(&build, &body, &arena)) return;
    blockpage_end end = blockpage_close(&build, &lines, &arena);
    fuzz_require(core_arena_used(&arena) == 0 && (end.verdict == BLOCKPAGE_FITS || end.verdict == BLOCKPAGE_SPOILT));
    if (end.verdict == BLOCKPAGE_SPOILT) return;
    fuzz_require(screenframe_room_of(&room, core_buf_str(&lines), &arena) && screenframe_room_enough(&room));
    fuzz_require(screenframe_room_at_once(&room));
    fuzz_require(room.values == build.room.values && room.components == build.room.components);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const char parts[] = "[{\"id\":\"c_body\",\"component\":\"Column\",\"children\":[]}]";
    if (size < 2 || size > FUZZ_LARGEST) return 0;
    core_str_t given = {.ptr = (const char *)data + 1, .len = size - 1};
    if (data[0] % 3 == 0) {
        fuzz_page(given, core_str_from_cstr("{}"), core_str_from_cstr("/"));
    } else if (data[0] % 3 == 1) {
        fuzz_page(core_str_from_cstr(parts), given, core_str_from_cstr("/"));
    } else {
        fuzz_page(core_str_from_cstr(parts), core_str_from_cstr("{}"), given);
    }
    return 0;
}
