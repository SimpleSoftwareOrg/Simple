#include "lib/view/blockpage/columns/blockpage_columns.h"

#include "lib/view/screenframe/screenframe_put.h"

enum { MAIN_WEIGHT_OF_THIRDS = 2 };

bool blockpage_columns_two(const blockpage_columns *columns) {
    uint32_t all = (UINT32_C(1) << columns->count) - 1;
    uint32_t side = columns->beside | columns->aside;
    return columns->asked && side != 0 && (all & ~side & ~columns->empty) != 0;
}

bool blockpage_columns_thirds(const blockpage_columns *columns) {
    return blockpage_columns_two(columns) && columns->beside == 0;
}

void blockpage_columns_names(core_buf_t *out, const blockpage_columns *columns) {
    if (blockpage_columns_two(columns)) {
        frame_put(out, ",'_pair'", (core_str_t){0});
        return;
    }
    for (uint32_t index = 0; index < columns->count; index++) frame_put(out, ",'_~'", columns->keys[index]);
}

static void columns_one(core_buf_t *out, const blockpage_columns *columns, const char *name, bool right) {
    const char *before = "'_~'";
    uint32_t side = columns->beside | columns->aside;
    uint32_t weight = !right && blockpage_columns_thirds(columns) ? MAIN_WEIGHT_OF_THIRDS : 1;
    frame_put(out, ",{'id':'~','component':'Column','weight':", core_str_from_cstr(name));
    core_buf_put_u64(out, weight);
    frame_put(out, ",'children':[", (core_str_t){0});
    for (uint32_t index = 0; index < columns->count; index++) {
        if (((side >> index & 1) == 1) != right) continue;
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
