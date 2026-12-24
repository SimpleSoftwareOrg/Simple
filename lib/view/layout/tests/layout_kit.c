#include "lib/view/layout/tests/layout_kit.h"

#include <string.h>

layout_rc kit_read(layout *tree, const char *text) {
    memset(tree, 0xa5, sizeof *tree);
    return layout_read(tree, core_str_from_cstr(text));
}

const char *kit_write(const layout *tree) {
    static char bytes[LAYOUT_TEXT_MAX + 1];
    core_buf_t text;
    return core_buf_init(&text, bytes, sizeof bytes) && layout_write(tree, &text) ? core_buf_cstr(&text) : "not written";
}

bool kit_is_empty(const layout *tree) {
    static const layout empty;
    return memcmp(tree, &empty, sizeof empty) == 0;
}
