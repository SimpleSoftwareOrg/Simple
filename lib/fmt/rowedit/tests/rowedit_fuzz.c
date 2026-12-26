#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/rowedit/rowedit.h"

enum { FUZZ_HEAD = 4, FUZZ_WORDS = 6, FUZZ_TEXT = 1024, FUZZ_ROOM = 2048 };

static char fuzz_text[FUZZ_TEXT];
static char fuzz_before[FUZZ_TEXT];
static char fuzz_parts[2][64];
static char fuzz_room[2][FUZZ_ROOM + 1];

static const char *const fuzz_spelling[] = {
    "k = [", "]",  "\n", "\n",        "\"a\"", "\"b\"", ", ", ",", " ", "    ",          "#",
    "'",     "\"", "\\", "{ a = 1 }", "[",     "}",     "k",  "a", "b", "m = [\"a\"]\n",
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void rowedit_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static core_str_t rowedit_fuzz_spell(char *storage, size_t room, const uint8_t *data, size_t size) {
    core_buf_t into;
    rowedit_fuzz_require(core_buf_init(&into, storage, room));
    for (size_t place = 0; place < size && !core_buf_overflow(&into); place++) {
        core_buf_put_str(
            &into, core_str_from_cstr(fuzz_spelling[data[place] % (sizeof fuzz_spelling / sizeof fuzz_spelling[0])]));
    }
    return core_buf_str(&into);
}

static rowedit_row rowedit_fuzz_row(const uint8_t *data) {
    core_str_t nothing = {NULL, 0};
    core_str_t key = core_str_from_cstr("k");
    core_str_t old_text = rowedit_fuzz_spell(fuzz_parts[0], sizeof fuzz_parts[0], data + FUZZ_HEAD, data[1] % 4u);
    core_str_t new_text =
        rowedit_fuzz_spell(fuzz_parts[1], sizeof fuzz_parts[1], data + FUZZ_HEAD + 3, data[1] / 4u % 4u);
    switch (data[0] % 6u) {
        case 0u: return (rowedit_row){ROWEDIT_END, nothing, nothing, new_text};
        case 1u: return (rowedit_row){ROWEDIT_LIST, key, nothing, new_text};
        case 2u: return (rowedit_row){ROWEDIT_SWAP, nothing, old_text, new_text};
        case 3u: return (rowedit_row){ROWEDIT_DROP, nothing, old_text, nothing};
        case 4u: return (rowedit_row){ROWEDIT_DROP, key, old_text, nothing};
        default: return (rowedit_row){(rowedit_kind)(data[0] % 7u), key, old_text, new_text};
    }
}

static rowedit_answer rowedit_fuzz_apply(uint32_t which, core_str_t text, const rowedit_row *row, size_t room) {
    core_buf_t into;
    rowedit_answer answer;
    memset(fuzz_room[which], 0x5A, sizeof fuzz_room[which]);
    rowedit_fuzz_require(core_buf_init(&into, fuzz_room[which], room));
    answer = rowedit_apply(&into, text, row);
    rowedit_fuzz_require(fuzz_room[which][room] == 0x5A && !core_buf_overflow(&into));
    if (answer.code == ROWEDIT_SAME) {
        rowedit_fuzz_require(core_str_eq(core_buf_str(&into), text));
    } else if (answer.code != ROWEDIT_CHANGED) {
        rowedit_fuzz_require(core_buf_len(&into) == 0u);
    }
    return answer;
}

static void rowedit_fuzz_text(core_str_t text, const rowedit_row *row, size_t room) {
    rowedit_answer answer;
    if (text.len > 0u) {
        memcpy(fuzz_before, text.ptr, text.len);
    }
    (void)rowedit_fuzz_apply(0, text, row, room);
    answer = rowedit_fuzz_apply(0, text, row, FUZZ_ROOM);
    rowedit_fuzz_require(text.len == 0u || memcmp(fuzz_before, text.ptr, text.len) == 0);
    rowedit_fuzz_require(answer.code != ROWEDIT_NO_ROOM);
    if (answer.code == ROWEDIT_CHANGED) {
        core_str_t written = core_str_from_cstr(fuzz_room[0]);
        rowedit_fuzz_require(memchr(text.ptr == NULL ? "" : text.ptr, '\0', text.len) != NULL ||
                             rowedit_fuzz_apply(1, written, row, FUZZ_ROOM).code == ROWEDIT_SAME);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    rowedit_row row;
    size_t room;
    if (size < FUZZ_HEAD + FUZZ_WORDS) {
        return 0;
    }
    row = rowedit_fuzz_row(data);
    room = (data[2] * 256u + data[3]) % FUZZ_ROOM;
    data += FUZZ_HEAD + FUZZ_WORDS;
    size -= FUZZ_HEAD + FUZZ_WORDS;
    rowedit_fuzz_text((core_str_t){(const char *)data, size < FUZZ_TEXT ? size : FUZZ_TEXT}, &row, room % (size + 16u));
    rowedit_fuzz_text(rowedit_fuzz_spell(fuzz_text, sizeof fuzz_text, data, size), &row, room);
    return 0;
}
