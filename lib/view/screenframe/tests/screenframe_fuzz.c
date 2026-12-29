#include <stdlib.h>
#include <string.h>

#include "lib/view/screenframe/tests/screenframe_kit.h"

enum { FUZZ_HEAD = 2, FUZZ_LINES = 90, FUZZ_ROOM = 170, FUZZ_ARENA = 4194304, FUZZ_NARROWEST = 2000, FUZZ_LETTER = 10000, FUZZ_SIGN_BYTES = 4 };

static void fuzz_require(bool good) {
    if (!good) abort();
}

static size_t fuzz_plain(const uint8_t *data, size_t size, char *plain) {
    size_t count = 0;
    for (size_t index = 0; index < size; index++) {
        if (data[index] != '\n') plain[count++] = (char)data[index];
    }
    return count;
}

static uint32_t fuzz_lines(core_str_t piece, uint32_t line) {
    uint32_t count = 1;
    size_t start = 0;
    for (size_t index = 0; index <= piece.len; index++) {
        if (index < piece.len && piece.ptr[index] != '\n') continue;
        fuzz_require((index - start) * FUZZ_NARROWEST <= (size_t)line * FUZZ_LETTER * FUZZ_SIGN_BYTES);
        start = index + 1;
        count += index < piece.len ? 1u : 0u;
    }
    return count;
}

static size_t fuzz_collect(const screenframe_part *part, uint32_t line, char *shown) {
    size_t count = 0;
    size_t bytes = 0;
    for (uint32_t piece = 0; piece < part->piece_count; piece++) {
        core_str_t words = part->pieces[piece];
        fuzz_require(fuzz_lines(words, line) <= SCREENFRAME_PIECE_LINES);
        bytes += words.len + 1;
        for (size_t index = 0; index < words.len; index++) {
            if (words.ptr[index] != '\n') shown[count++] = words.ptr[index];
        }
    }
    fuzz_require(bytes <= SCREENFRAME_PART_BYTES);
    return count;
}

static void fuzz_text(const uint8_t *data, size_t size, uint32_t line) {
    static char plain[SCREENFRAME_TEXT_MAX];
    static char shown[SCREENFRAME_TEXT_MAX];
    static screenframe_part part;
    core_str_t words = {.ptr = (const char *)data, .len = size};
    screenframe_letters letters = screenframe_kit_letters("regular");
    bool can = screenframe_judge(&letters, words) == SCREENFRAME_SHOWN;
    bool first = screenframe_kit_part(words, line, 1, &part);
    fuzz_require(!first || can);
    if (!first) return;
    size_t count = 0;
    uint32_t parts = part.parts;
    for (uint32_t number = 1; number <= parts; number++) {
        fuzz_require(screenframe_kit_part(words, line, number, &part) && part.parts == parts);
        count += fuzz_collect(&part, line, shown + count);
    }
    fuzz_require(count == fuzz_plain(data, size, plain) && memcmp(plain, shown, count) == 0);
}

static void fuzz_list(const uint8_t *data, size_t size) {
    static screenframe_signs signs;
    static const screenframe_signs nothing;
    bool good = screenframe_kit_read(&signs, (core_str_t){.ptr = (const char *)data, .len = size});
    fuzz_require(good ? signs.face_count > 0 : memcmp(&signs, &nothing, sizeof nothing) == 0);
}

static core_str_t fuzz_line(const char *before, core_str_t given, const char *after) {
    static char line[SCREENFRAME_LINES_MAX];
    core_buf_t out;
    (void)core_buf_init(&out, line, sizeof line);
    core_buf_put_str(&out, core_str_from_cstr(before));
    core_buf_put_str(&out, given);
    core_buf_put_str(&out, core_str_from_cstr(after));
    return core_buf_str(&out);
}

static void fuzz_room(core_str_t given) {
    static _Alignas(16) unsigned char bytes[FUZZ_ARENA];
    core_arena_t arena;
    screenframe_room room;
    (void)core_arena_init(&arena, bytes, sizeof bytes);
    core_str_t lines = fuzz_line("{\"createSurface\":{\"surfaceId\":\"p1\",\"components\":[{\"id\":\"root\"}],\"dataModel\":", given, "}}\n");
    bool page = screenframe_room_of(&room, lines, &arena);
    fuzz_require(!page || (room.components > 0 && room.values > 0 && room.data_lines == 1 && room.message > 0));
    lines = fuzz_line("{\"updateDataModel\":{\"surfaceId\":\"p1\",\"value\":1,\"path\":", given, "}}\n");
    bool fresh = screenframe_room_refresh(&room, lines, &arena);
    fuzz_require(!fresh || (room.values == 2 && !core_str_eq(given, core_str_from_cstr("\"/form\""))));
    fuzz_require(core_arena_used(&arena) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < FUZZ_HEAD || size - FUZZ_HEAD > SCREENFRAME_TEXT_MAX) return 0;
    if (data[0] >= FUZZ_ROOM) {
        fuzz_room((core_str_t){.ptr = (const char *)data + 1, .len = size - 1});
    } else if (data[0] >= FUZZ_LINES) {
        fuzz_list(data + 1, size - 1);
    } else {
        fuzz_text(data + 1, size - 1, data[0]);
    }
    return 0;
}
