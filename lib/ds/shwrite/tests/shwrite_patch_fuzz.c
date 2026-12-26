#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/ds/shwrite/tests/shwrite_kit.h"
#include "lib/fmt/textdiff/textdiff.h"

enum { FUZZ_LINES = 64, FUZZ_ROOM = 16384 };

static textdiff g_diff;
static char g_old[FUZZ_ROOM];
static char g_new[FUZZ_ROOM];
static char g_patch[FUZZ_ROOM];
static char g_front[FUZZ_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void patch_require(bool holds) {
    if (!holds) abort();
}

static core_str_t build_text(char *room, const uint8_t *data, size_t size, bool bare_end) {
    core_buf_t buf;
    patch_require(core_buf_init(&buf, room, FUZZ_ROOM));
    size_t lines = size > FUZZ_LINES ? FUZZ_LINES : size;
    for (size_t index = 0; index < lines; index++) {
        char letter = (char)('a' + (data[index] % 3u));
        core_buf_put_char(&buf, letter);
        if (index + 1u < lines || !bare_end) core_buf_put_char(&buf, '\n');
    }
    return core_buf_str(&buf);
}

static bool make_patch_diff(core_str_t old_text, core_str_t new_text, uint32_t around, core_buf_t *patch) {
    textdiff_ask ask = {
        .old_name = core_str_from_cstr("a/f"),
        .new_name = core_str_from_cstr("b/f"),
        .old_text = old_text,
        .new_text = new_text,
        .around = around,
    };
    if (textdiff_begin(&g_diff, &ask) != TEXTDIFF_CHANGED) return false;
    patch_require(core_buf_init(patch, g_patch, FUZZ_ROOM));
    core_str_t piece = {0};
    while (textdiff_next(&g_diff, &piece)) core_buf_put_str(patch, piece);
    patch_require(!core_buf_overflow(patch));
    return true;
}

static void require_refused(core_str_t patch) {
    const shwrite_kit_state *state = shwrite_kit_ask_str("patch", patch);
    patch_require(state->sound && state->answer == SHWRITE_REFUSED);
}

static void fuzz_lost(core_buf_t *patch) {
    core_buf_t front;
    patch_require(core_buf_init(&front, g_front, FUZZ_ROOM));
    core_buf_put_str(&front, core_str_from_cstr("Only in a: x\n"));
    core_buf_put_str(&front, core_buf_str(patch));
    patch_require(!core_buf_overflow(&front));
    require_refused(core_buf_str(&front));
    core_buf_put_str(patch, core_str_from_cstr("+x\n"));
    require_refused(core_buf_str(patch));
}

static void fuzz_roundtrip(const uint8_t *data, size_t size) {
    if (size < 3) return;
    size_t cut = data[2] % (size - 2u);
    core_str_t old_text = build_text(g_old, data + 3, cut, (data[1] & 1u) != 0);
    core_str_t new_text = build_text(g_new, data + 3u + cut, size - 3u - cut, (data[1] & 2u) != 0);
    core_buf_t patch;
    if (!make_patch_diff(old_text, new_text, data[0] % 4u, &patch)) return;
    shwrite_kit_open();
    memcpy(g_old + old_text.len, "", 1);
    patch_require(shwrite_kit_set("f", TREEROWS_PLAIN, g_old));
    const shwrite_kit_state *state = shwrite_kit_ask_str("patch", core_buf_str(&patch));
    patch_require(state->sound && state->answer == SHWRITE_DONE);
    core_str_t got = {0};
    treerows_mode mode = TREEROWS_PLAIN;
    patch_require(shwrite_kit_after("f", &got, &mode) && core_str_eq(got, new_text));
    fuzz_lost(&patch);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0) return 0;
    if ((data[0] & 1u) == 0) {
        patch_require(shwrite_kit_usual());
        const shwrite_kit_state *state = shwrite_kit_ask_str("patch", (core_str_t){(const char *)data, size});
        patch_require(state->sound && (state->answer == SHWRITE_DONE || state->answer == SHWRITE_REFUSED));
        return 0;
    }
    fuzz_roundtrip(data + 1, size - 1u);
    return 0;
}
