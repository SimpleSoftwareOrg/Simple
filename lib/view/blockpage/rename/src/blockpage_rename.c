#include "lib/view/blockpage/rename/blockpage_rename.h"
#include "lib/view/screenframe/screenframe_put.h"

static const char rename_facts[] = "/page/";

static bool rename_stays(core_str_t path) {
    return core_str_starts_with(path, core_str_from_cstr(rename_facts));
}

void blockpage_rename_path(blockpage_rename *rename, core_str_t path) {
    core_buf_truncate(rename->text, 0);
    if (path.len > 0 && path.ptr[0] == '/' && !rename_stays(path)) {
        core_buf_put_char(rename->text, '/');
        core_buf_put_str(rename->text, rename->key);
    }
    core_buf_put_str(rename->text, path);
    frame_put_string(rename->out, core_buf_str(rename->text));
}

static void blockpage_rename_template(blockpage_rename *rename, core_str_t words) {
    core_str_t mark = core_str_from_cstr("${/");
    core_buf_truncate(rename->text, 0);
    for (size_t place = 0; place < words.len; place++) {
        core_str_t rest = {.ptr = words.ptr + place, .len = words.len - place};
        if (core_str_starts_with(rest, mark) && !rename_stays((core_str_t){.ptr = rest.ptr + mark.len - 1, .len = rest.len - mark.len + 1})) {
            core_buf_put_str(rename->text, mark);
            core_buf_put_str(rename->text, rename->key);
            place += mark.len - 1;
        }
        core_buf_put_char(rename->text, words.ptr[place]);
    }
    frame_put_string(rename->out, core_buf_str(rename->text));
}

static void blockpage_rename_open(blockpage_rename *rename, const json_value_t *value, bool args) {
    if (rename->depth == BLOCKPAGE_RENAME_DEPTH) {
        rename->broken = true;
        return;
    }
    core_buf_put_char(rename->out, json_type(value) == JSON_OBJECT ? '{' : '[');
    rename->stops[rename->depth] = (blockpage_rename_stop){.value = value, .args = args};
    rename->depth++;
}

static void blockpage_rename_enter(blockpage_rename *rename, core_str_t key, const json_value_t *value, bool args) {
    core_str_t text = {0};
    if (json_type(value) == JSON_OBJECT || json_type(value) == JSON_ARRAY) {
        blockpage_rename_open(rename, value, core_str_eq(key, core_str_from_cstr("args")));
    } else if (json_get_str(value, &text) && core_str_eq(key, core_str_from_cstr("@path"))) {
        blockpage_rename_path(rename, text);
    } else if (args && json_get_str(value, &text)) {
        blockpage_rename_template(rename, text);
    } else {
        frame_put_value(rename->out, value);
    }
}

static void blockpage_rename_step(blockpage_rename *rename) {
    blockpage_rename_stop *stop = &rename->stops[rename->depth - 1];
    bool object = json_type(stop->value) == JSON_OBJECT;
    size_t place = stop->next;
    if (place == json_len(stop->value)) {
        core_buf_put_char(rename->out, object ? '}' : ']');
        rename->depth--;
        return;
    }
    stop->next++;
    if (place > 0) core_buf_put_char(rename->out, ',');
    core_str_t key = object ? json_key_at(stop->value, place) : (core_str_t){0};
    if (object) {
        frame_put_string(rename->out, key);
        core_buf_put_char(rename->out, ':');
    }
    blockpage_rename_enter(rename, key, json_at(stop->value, place), stop->args);
}

bool blockpage_rename_value(blockpage_rename *rename, const json_value_t *value) {
    rename->depth = 0;
    blockpage_rename_enter(rename, (core_str_t){0}, value, false);
    while (rename->depth > 0 && !rename->broken) blockpage_rename_step(rename);
    return !rename->broken;
}
