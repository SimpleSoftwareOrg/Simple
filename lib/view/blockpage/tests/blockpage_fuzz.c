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
    (void)core_arena_init(&arena, bytes, sizeof bytes);
    (void)core_buf_init(&lines, written, sizeof written);
    if (!blockpage_open(&build, &page)) page.route = core_str_from_cstr("/");
    fuzz_require(blockpage_open(&build, &page));
    if (!blockpage_finished(&build, &body, &arena)) fuzz_require(build.said != NULL);
    blockpage_end end = blockpage_close(&build, &lines, &arena);
    fuzz_require(core_arena_used(&arena) == 0 && end.verdict == BLOCKPAGE_FITS);
    fuzz_require(screenframe_room_of(&room, core_buf_str(&lines), &arena) && screenframe_room_enough(&room));
    fuzz_require(screenframe_room_at_once(&room));
    fuzz_require(room.values == build.room.values && room.components == build.room.components);
}

static const blockpage_block *fuzz_block(uint8_t drawn) {
    static const char *const keys[] = {"b1", "b2", "b3", "b4", "b5", "b6", "b7", "b8", "b9", "b10", "b11", "b12"};
    static uint32_t place;
    static blockpage_block block;
    place = (place + 1) % (sizeof keys / sizeof *keys);
    block = (blockpage_block){.key = core_str_from_cstr(keys[place]), .title = core_str_from_cstr("Part"), .line = core_str_from_cstr("A line"),
                             .open = core_str_from_cstr("/"), .card = (drawn & 1) != 0, .beside = (drawn & 2) != 0,
                             .folded = (drawn & 4) != 0, .quiet = (drawn & 8) != 0};
    if ((drawn & 16) != 0 && block.card) {
        block.leads[0] = core_str_from_cstr("item waits");
        block.leads[1] = core_str_from_cstr("items wait");
    }
    return &block;
}

static void fuzz_blocks(const uint8_t *drawn, size_t size) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[BLOCKPAGE_SCRATCH_BYTES];
    static char written[BLOCKPAGE_BUFFER_BYTES];
    static blockpage build;
    core_arena_t arena;
    core_buf_t lines;
    screenframe_room room;
    static blockpage_page page;
    uint32_t count = (uint32_t)(size < BLOCKPAGE_BLOCKS ? size : BLOCKPAGE_BLOCKS);
    page = (blockpage_page){.title = {"Page", 4}, .person = {"Ash", 3}, .route = {"/", 1}, .block_count = count, .wide = drawn[0] * 8U,
                           .pair = (drawn[0] & 1) != 0};
    (void)core_arena_init(&arena, bytes, sizeof bytes);
    (void)core_buf_init(&lines, written, sizeof written);
    fuzz_require(blockpage_open(&build, &page));
    for (uint32_t index = 0; index < count; index++) {
        fuzz_require(blockpage_put(&build, index, fuzz_block(drawn[index]), &arena));
    }
    blockpage_end end = blockpage_close(&build, &lines, &arena);
    fuzz_require(core_arena_used(&arena) == 0 && end.verdict == BLOCKPAGE_FITS);
    fuzz_require(screenframe_room_of(&room, core_buf_str(&lines), &arena) && screenframe_room_enough(&room));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const char parts[] = "[{\"id\":\"c_body\",\"component\":\"Column\",\"children\":[]}]";
    if (size < 2 || size > FUZZ_LARGEST) return 0;
    core_str_t given = {.ptr = (const char *)data + 1, .len = size - 1};
    if (data[0] % 4 == 3) {
        fuzz_blocks(data + 1, size - 1);
    } else if (data[0] % 3 == 0) {
        fuzz_page(given, core_str_from_cstr("{}"), core_str_from_cstr("/"));
    } else if (data[0] % 3 == 1) {
        fuzz_page(core_str_from_cstr(parts), given, core_str_from_cstr("/"));
    } else {
        fuzz_page(core_str_from_cstr(parts), core_str_from_cstr("{}"), given);
    }
    return 0;
}
