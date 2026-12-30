#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/layout/tests/layout_kit.h"

enum { WORDS_IN_A_LINE = 5, LINE_BYTES = 128, PIECES = 16, STARTS = 6 };

static const char *const starts[STARTS] = {
    "tabs(a)",
    "row(500:tabs(a,b),500:column(500:tabs(c),500:tabs(d)))",
    "row(500:column(500:row(500:column(500:tabs(a),500:tabs(b)),500:tabs(c)),500:tabs(d)),500:tabs(e,f))",
    "row(1:tabs(a),1:tabs(b),1:tabs(c),1:tabs(d),1:tabs(e),1:tabs(f),1:tabs(k),993:tabs(h,i,j))",
    "left(280:tabs(a));right(-300:column(500:tabs(b),500:tabs(c)));bottom(220:row(500:tabs(d),500:tabs(e)));tiles(2:f,1:g);phone(f,a,g)",
    "left(280:tabs(a));bottom(220:tabs(b,c*));tabs(d);phone(d)",
};

static const char *const pieces[WORDS_IN_A_LINE][PIECES] = {
    {"move", "move", "add", "add", "close", "share", "", "undo", "side", "side", "tile", "tiles", "tabs", "open", "phone", "phone"},
    {"a", "b", "c", "d", "e", "f", "1", "2", "left", "right", "bottom", "g", "h", "i", "3", "A"},
    {"into", "left", "right", "top", "bottom", "300", "", "beside", "side", "side", "fold", "unfold", "0", "1", "2", "-"},
    {"a", "b", "c", "d", "e", ".", "", "g", "left", "right", "bottom", "top", "", "", "", "f"},
    {"", "", "", "", "0", "1", "2", "9", "", "", "", "", "", "", "", ""},
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void check(layout *tree, core_str_t change) {
    static layout before;
    static layout spare;
    before = *tree;
    if (layout_change(tree, change, &spare) != LAYOUT_OK) {
        if (memcmp(tree, &before, sizeof before) != 0) abort();
        return;
    }
    if (layout_read(&spare, core_str_from_cstr(layout_kit_write(tree))) != LAYOUT_OK) abort();
    if (memcmp(tree, &spare, sizeof spare) != 0) abort();
}

static void check_pieces(layout *tree, const uint8_t *data) {
    char bytes[LINE_BYTES];
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) abort();
    for (uint32_t word = 0; word < WORDS_IN_A_LINE; word++) {
        const char *piece = pieces[word][data[word] % PIECES];
        if (word > 0 && piece[0] != '\0') core_buf_put_char(&line, ' ');
        core_buf_put_str(&line, core_str_from_cstr(piece));
    }
    check(tree, core_buf_str(&line));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static layout tree;
    if (kit_read(&tree, starts[size % STARTS]) != LAYOUT_OK) abort();
    check(&tree, (core_str_t){.ptr = (const char *)data, .len = size});
    for (size_t start = 0; start + WORDS_IN_A_LINE <= size; start += WORDS_IN_A_LINE) check_pieces(&tree, data + start);
    return 0;
}
