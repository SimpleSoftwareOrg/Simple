#include "lib/view/blockpage/columns/blockpage_columns.h"

#include "lib/view/screenframe/screenframe_put.h"

bool blockpage_columns_two(const blockpage_columns *columns) {
    uint32_t all = (UINT32_C(1) << columns->count) - 1;
    return columns->asked && columns->beside != 0 && columns->beside != all;
}

void blockpage_columns_names(core_buf_t *out, const blockpage_columns *columns) {
    if (blockpage_columns_two(columns)) {
        frame_put(out, ",'_pair'", (core_str_t){0});
        return;
    }
    for (uint32_t index = 0; index < columns->count; index++) frame_put(out, ",'_~'", columns->keys[index]);
}

static void columns_one(core_buf_t *out, const blockpage_columns *columns, const char *name, bool beside) {
    const char *before = "'_~'";
    frame_put(out, ",{'id':'~','component':'Column','weight':1,'children':[", core_str_from_cstr(name));
    for (uint32_t index = 0; index < columns->count; index++) {
        if (((columns->beside >> index & 1) == 1) != beside) continue;
        frame_put(out, before, columns->keys[index]);
        before = ",'_~'";
    }
    frame_put(out, "]}", (core_str_t){0});
}

void blockpage_columns_parts(core_buf_t *out, const blockpage_columns *columns) {
    if (!blockpage_columns_two(columns)) return;
    frame_put(out, ",{'id':'_pair','component':'Row','align':'start','children':['_pair__main','_pair__side']}", (core_str_t){0});
    columns_one(out, columns, "_pair__main", false);
    columns_one(out, columns, "_pair__side", true);
}
