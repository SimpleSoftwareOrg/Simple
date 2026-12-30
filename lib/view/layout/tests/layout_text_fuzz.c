#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/layout/tests/layout_kit.h"

enum { TEXT_BYTES = LAYOUT_TEXT_MAX + 64, EDIT_BYTES = 3, CUT_MOST = 6 };

static const char start[] = "left(280:tabs(f));bottom(-220:tabs(g));row(600:tabs(a,b*),400:column(500:tabs(c),500:tiles(2:d)));phone(b,f)";
static const char *const pieces[] = {"row(500:", "column(500:", "),500:", ",500:", "tabs(", ")", ",", "*", "a", "e", "1", "0", "_", "",
                                     "left(280:", "right(-960:", "bottom(159:", ";", "tiles(1:", ";phone(", "-", "2:"};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static size_t edit(char *text, size_t length, const uint8_t *data) {
    const char *piece = pieces[data[1] % (sizeof pieces / sizeof pieces[0])];
    size_t place = data[0] % (length + 1);
    size_t cut = data[2] % CUT_MOST;
    size_t added = strlen(piece);
    if (cut > length - place) cut = length - place;
    if (length - cut + added > TEXT_BYTES) return length;
    memmove(text + place + added, text + place + cut, length - place - cut);
    memcpy(text + place, piece, added);
    return length - cut + added;
}

static void check(core_str_t text) {
    static layout tree;
    const char *again;
    if (layout_read(&tree, text) != LAYOUT_OK) {
        if (!kit_is_empty(&tree)) abort();
        return;
    }
    again = layout_kit_write(&tree);
    if (strlen(again) != text.len || memcmp(again, text.ptr, text.len) != 0) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char text[TEXT_BYTES];
    size_t length = strlen(start);
    memcpy(text, start, length);
    check((core_str_t){.ptr = (const char *)data, .len = size});
    for (size_t place = 0; place + EDIT_BYTES <= size; place += EDIT_BYTES) {
        length = edit(text, length, data + place);
        check((core_str_t){.ptr = text, .len = length});
    }
    return 0;
}
