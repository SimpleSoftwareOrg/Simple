#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/textdiff/tests/textdiff_kit.h"
#include "lib/fmt/textdiff/textdiff.h"

enum { FUZZ_HEAD = 2, FUZZ_TEXT = 4096, FUZZ_ROOM = 32768, FUZZ_AROUND = 6, FUZZ_PARTS = 11 };

static char fuzz_text[2][FUZZ_TEXT];
static char fuzz_patch[FUZZ_ROOM];
static char fuzz_applied[FUZZ_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void textdiff_fuzz_require(bool holds) {
    if (!holds) abort();
}

static core_str_t textdiff_fuzz_spell(uint32_t which, const uint8_t *data, size_t size) {
    static const char *const parts[FUZZ_PARTS] = {
        "a\n", "b\n", "\n", "}\n", "-- a/x\n", "++ b/x\n", "@@ -1 +1 @@\n", "\\ No newline at end of file\n", "_d\n", "x", "\xD0\xB4",
    };
    core_buf_t into;
    textdiff_fuzz_require(core_buf_init(&into, fuzz_text[which], FUZZ_TEXT));
    for (size_t place = 0; place < size && place < TEXTDIFF_KIT_LINES; place++) {
        core_buf_put_str(&into, core_str_from_cstr(parts[data[place] % FUZZ_PARTS]));
    }
    return core_buf_str(&into);
}

static core_str_t textdiff_fuzz_raw(const uint8_t *data, size_t size) {
    core_str_t text = {.ptr = (const char *)data, .len = size < FUZZ_TEXT ? size : FUZZ_TEXT};
    uint32_t lines = 0;
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] == '\n') lines++;
        if (lines == TEXTDIFF_KIT_LINES) text.len = place + 1u;
    }
    return text;
}

static bool textdiff_fuzz_has_zero(core_str_t text) {
    return text.len != 0 && memchr(text.ptr, '\0', text.len) != NULL;
}

static textdiff_answer textdiff_fuzz_wanted(const textdiff_ask *ask) {
    if (core_str_eq(ask->old_text, ask->new_text)) return TEXTDIFF_SAME;
    return textdiff_fuzz_has_zero(ask->old_text) || textdiff_fuzz_has_zero(ask->new_text) ? TEXTDIFF_BINARY : TEXTDIFF_CHANGED;
}

static textdiff_counts textdiff_fuzz_check(const textdiff_ask *ask) {
    core_buf_t patch;
    core_buf_t applied;
    textdiff_answer answer;
    textdiff_counts counts;
    textdiff_fuzz_require(core_buf_init(&patch, fuzz_patch, FUZZ_ROOM) && core_buf_init(&applied, fuzz_applied, FUZZ_ROOM));
    answer = textdiff_kit_write(ask, &patch);
    counts = textdiff_kit_counts();
    textdiff_fuzz_require(answer == textdiff_fuzz_wanted(ask) && !core_buf_overflow(&patch));
    textdiff_fuzz_require((answer == TEXTDIFF_SAME) == (core_buf_len(&patch) == 0));
    if (answer == TEXTDIFF_BINARY) return counts;
    textdiff_fuzz_require(textdiff_kit_apply(ask->old_text, core_buf_str(&patch), &applied));
    textdiff_fuzz_require(core_str_eq(core_buf_str(&applied), ask->new_text));
    textdiff_fuzz_require(counts.added == textdiff_kit_marked().added && counts.removed == textdiff_kit_marked().removed);
    textdiff_fuzz_require(counts.added + counts.removed == textdiff_kit_smallest(ask->old_text, ask->new_text));
    return counts;
}

static void textdiff_fuzz_pair(core_str_t old_text, core_str_t new_text, uint32_t around) {
    textdiff_ask ask = textdiff_kit_ask(old_text, new_text);
    textdiff_ask exchanged = textdiff_kit_ask(new_text, old_text);
    textdiff_counts counts;
    textdiff_counts back;
    ask.around = around;
    exchanged.around = around;
    counts = textdiff_fuzz_check(&ask);
    back = textdiff_fuzz_check(&exchanged);
    textdiff_fuzz_require(counts.added == back.removed && counts.removed == back.added);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t old_text;
    uint32_t around;
    size_t cut;
    if (size < FUZZ_HEAD) return 0;
    around = data[0] % FUZZ_AROUND;
    size -= FUZZ_HEAD;
    cut = data[1] % (size + 1u);
    data += FUZZ_HEAD;
    textdiff_fuzz_pair(textdiff_fuzz_raw(data, cut), textdiff_fuzz_raw(data + cut, size - cut), around);
    old_text = textdiff_fuzz_spell(0, data, cut);
    textdiff_fuzz_pair(old_text, textdiff_fuzz_spell(1, data + cut, size - cut), around);
    return 0;
}
