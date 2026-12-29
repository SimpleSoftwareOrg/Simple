#include "lib/view/blockpage/rename/blockpage_put.h"

#include <stddef.h>
#include <stdint.h>

#include "lib/view/screenframe/screenframe_put.h"

void blockpage_list_name(core_buf_t *out, core_str_t key, core_str_t source, bool first) {
    core_buf_put_str(out, key);
    if (first) return;
    core_buf_put_char(out, '_');
    core_buf_put_str(out, source);
}

void blockpage_go(core_buf_t *out, const char *name, core_str_t address) {
    frame_put(out, ",'action':{'event':{'name':'~.", core_str_from_cstr(name));
    core_buf_put_str(out, address);
    frame_put(out, "'}}}", (core_str_t){0});
}

void blockpage_next(core_buf_t *out) {
    core_str_t written = core_buf_str(out);
    if (written.len > 0 && written.ptr[written.len - 1] != '[') core_buf_put_char(out, ',');
}

void blockpage_put_around(core_buf_t *out, const blockpage_put_list *list, bool head) {
    core_str_t end = core_str_from_cstr(head ? "head" : "more");
    frame_put(out, ",{'id':'~__", list->key);
    core_buf_put_str(out, list->part);
    frame_put(out, "__~','component':'Column','children':{'path':'/", end);
    core_buf_put_str(out, list->key);
    frame_put(out, "/~/", list->source);
    core_buf_put_str(out, end);
    frame_put(out, head ? "','componentId':'_place'}}" : "','componentId':'_more'}}", end);
}

void blockpage_put_weight(core_buf_t *out, const json_value_t *part) {
    int64_t weight = 0;
    if (!json_get_i64(json_obj_get(part, core_str_from_cstr("weight")), &weight) || weight <= 0) return;
    frame_put(out, ",'weight':", (core_str_t){0});
    core_buf_put_u64(out, (uint64_t)weight);
}

bool blockpage_put_child(core_str_t key) {
    static const char *const children[] = {"child", "trigger", "content"};
    for (size_t index = 0; index < sizeof children / sizeof *children; index++) {
        if (core_str_eq(key, core_str_from_cstr(children[index]))) return true;
    }
    return false;
}
