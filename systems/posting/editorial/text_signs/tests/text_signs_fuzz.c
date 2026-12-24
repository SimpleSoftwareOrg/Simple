#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/text_signs/text_signs.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_TEXT = 512, FUZZ_WORDS = 1024 };

static void must(bool holds) {
    if (!holds) __builtin_trap();
}

static void say_all(core_str_t text, const text_signs_found *found) {
    static char words[FUZZ_WORDS];
    posting_view_buf buf = {.data = words, .cap = sizeof words};
    text_signs_say_refused(&buf, text, found);
    must(!buf.overflow && (buf.used == 0u) == (found->refused == 0u));
    must(text_signs_look((core_str_t){words, buf.used}).refused == 0u);
    buf.used = 0u;
    text_signs_say_unseen(&buf, text);
    must(!buf.overflow && (buf.used == 0u) == (found->tabs + found->breaks + found->refused == 0u));
    must(text_signs_look((core_str_t){words, buf.used}).refused == 0u);
    buf.used = 0u;
    text_signs_say_changed(&buf, found);
    text_signs_put_stored(&buf, text);
    must(!buf.overflow);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char raw[FUZZ_TEXT];
    static char room[FUZZ_TEXT];
    core_str_t text = {raw, size};
    text_signs_found found;
    if (size == 0u || size > sizeof raw) return 0;
    memcpy(raw, data, size);
    found = text_signs_look(text);
    say_all(text, &found);
    must(text_signs_clean(&text, room, sizeof room) == (found.refused == 0u));
    if (found.refused != 0u) return 0;
    must(text.len == size - found.breaks);
    found = text_signs_look(text);
    must(found.tabs + found.breaks + found.refused == 0u);
    return 0;
}
