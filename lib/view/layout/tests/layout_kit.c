#include "lib/view/layout/tests/layout_kit.h"

#include <string.h>

layout_rc kit_read(layout *tree, const char *text) {
    memset(tree, 0xa5, sizeof *tree);
    return layout_read(tree, core_str_from_cstr(text));
}

const char *layout_kit_write(const layout *tree) {
    static char bytes[LAYOUT_TEXT_MAX + 1];
    core_buf_t text;
    return core_buf_init(&text, bytes, sizeof bytes) && layout_write(tree, &text) ? core_buf_cstr(&text) : "not written";
}

const char *kit_after(const char *before, const char *change) {
    static layout tree;
    static layout spare;
    if (kit_read(&tree, before) != LAYOUT_OK) return "not read";
    return layout_change(&tree, core_str_from_cstr(change), &spare) == LAYOUT_OK ? layout_kit_write(&tree) : "refused";
}

bool kit_is_empty(const layout *tree) {
    static const layout empty;
    return memcmp(tree, &empty, sizeof empty) == 0;
}
