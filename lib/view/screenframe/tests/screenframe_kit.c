#include "lib/view/screenframe/tests/screenframe_kit.h"

#include <string.h>

#include "lib/view/screenframe/signs_json.h"

enum { KIT_ARENA_BYTES = 4194304, KIT_ROOM_BYTES = 65536, KIT_PIECE_BYTES = 4096 };

const char *screenframe_kit_file(void) {
    return (const char *)signs_json;
}

bool screenframe_kit_read(screenframe_signs *signs, core_str_t file) {
    static _Alignas(16) unsigned char bytes[KIT_ARENA_BYTES];
    core_arena_t arena;
    return core_arena_init(&arena, bytes, sizeof bytes) && screenframe_signs_read(signs, file, &arena) && core_arena_used(&arena) == 0;
}

static const screenframe_signs *kit_signs(void) {
    static screenframe_signs signs;
    if (signs.face_count == 0 && !screenframe_kit_read(&signs, core_str_from_cstr(screenframe_kit_file()))) return NULL;
    return &signs;
}

screenframe_letters screenframe_kit_letters(const char *weight) {
    return (screenframe_letters){.signs = kit_signs(),
                                 .family = core_str_from_cstr("plain"),
                                 .weight = core_str_from_cstr(weight),
                                 .of_this_page = true,
                                 .as_they_stand = true};
}

screenframe_showing screenframe_kit_judge(const char *text) {
    screenframe_letters letters = screenframe_kit_letters("regular");
    return screenframe_judge(&letters, core_str_from_cstr(text));
}

bool screenframe_kit_part(core_str_t words, uint32_t line, uint32_t number, screenframe_part *part) {
    static char bytes[KIT_ROOM_BYTES];
    core_buf_t room;
    screenframe_text text = {.words = words, .letters = screenframe_kit_letters("regular"), .line = line, .part = number};
    return core_buf_init(&room, bytes, sizeof bytes) && screenframe_text_part(&text, &room, part);
}

const char *screenframe_kit_piece(const screenframe_part *part, uint32_t piece) {
    static char words[KIT_PIECE_BYTES];
    size_t count = piece < part->piece_count ? part->pieces[piece].len : 0;
    if (count >= sizeof words) return "too long";
    if (count > 0) memcpy(words, part->pieces[piece].ptr, count);
    words[count] = '\0';
    return words;
}
