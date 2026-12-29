#include "lib/view/blockpage/src/blockpage_internal.h"

static const char *const names_children[] = {"child", "trigger", "content"};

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

static void names_id(blockpage_work *work, core_str_t name) {
    frame_put(&work->parts, "'~__", work->key);
    core_buf_put_str(&work->parts, name);
    core_buf_put_char(&work->parts, '"');
}

static core_str_t names_form(const screendoc *doc, core_str_t name) {
    uint32_t index = screendoc_part_named(doc, name);
    return index < doc->part_count ? doc->parts[doc->parts[index].form].name : name;
}

static void names_list(blockpage_work *work, const json_value_t *children) {
    if (json_type(children) == JSON_OBJECT) {
        frame_put(&work->parts, "{'path':", (core_str_t){0});
        blockpage_rename_path(&work->rename, frame_key(children, "path"));
        frame_put(&work->parts, ",'componentId':", (core_str_t){0});
        names_id(work, names_form(work->block->doc, frame_key(children, "componentId")));
        core_buf_put_char(&work->parts, '}');
        return;
    }
    core_buf_put_char(&work->parts, '[');
    for (size_t index = 0; index < json_len(children); index++) {
        core_str_t name = {0};
        if (!json_get_str(json_at(children, index), &name)) work->broken = true;
        if (blockpage_name_gone(work, name)) continue;
        blockpage_next(&work->parts);
        names_id(work, name);
    }
    core_buf_put_char(&work->parts, ']');
}

static bool names_child(core_str_t key) {
    for (size_t index = 0; index < sizeof names_children / sizeof *names_children; index++) {
        if (core_str_eq(key, core_str_from_cstr(names_children[index]))) return true;
    }
    return false;
}

static bool names_second_filled(blockpage_work *work, core_str_t key, const json_value_t *value) {
    core_str_t choice = {0};
    if (!core_str_eq(key, core_str_from_cstr("variant")) || !json_get_str(value, &choice)) return false;
    if (!core_str_eq(choice, core_str_from_cstr("primary"))) return false;
    bool second = work->filled;
    work->filled = true;
    work->piece.filled = true;
    return second;
}

static void names_member(blockpage_work *work, core_str_t key, const json_value_t *value) {
    core_str_t name = {0};
    if (names_second_filled(work, key, value)) return;
    core_buf_put_char(&work->parts, ',');
    frame_put_string(&work->parts, key);
    core_buf_put_char(&work->parts, ':');
    if (core_str_eq(key, core_str_from_cstr("children"))) {
        names_list(work, value);
    } else if (names_child(key) && json_get_str(value, &name)) {
        names_id(work, name);
    } else if (!core_str_eq(key, core_str_from_cstr("action")) || !blockpage_link_put(work, value)) {
        if (!blockpage_rename_value(&work->rename, value)) work->broken = true;
    }
}

static void names_rest(blockpage_work *work, const json_value_t *part, const char *skipped) {
    for (size_t index = 0; index < json_len(part); index++) {
        core_str_t key = json_key_at(part, index);
        if (core_str_eq(key, core_str_from_cstr("id")) || core_str_eq(key, core_str_from_cstr(skipped))) continue;
        names_member(work, key, json_at(part, index));
    }
    core_buf_put_char(&work->parts, '}');
}

static void names_around(blockpage_work *work, const screendoc_part *part, uint32_t source, bool head) {
    core_buf_t *out = &work->parts;
    core_str_t list = core_str_from_cstr(head ? "head" : "more");
    frame_put(out, ",{'id':'~__", work->key);
    core_buf_put_str(out, part->name);
    frame_put(out, "__~','component':'Column','children':{'path':'/", list);
    core_buf_put_str(out, work->key);
    frame_put(out, "/~/", work->block->doc->sources[source].name);
    core_buf_put_str(out, list);
    frame_put(out, head ? "','componentId':'_place'}}" : "','componentId':'_more'}}", list);
}

static void names_weight(blockpage_work *work, const json_value_t *part) {
    int64_t weight = 0;
    if (!json_get_i64(json_obj_get(part, core_str_from_cstr("weight")), &weight) || weight <= 0) return;
    frame_put(&work->parts, ",'weight':", work->key);
    core_buf_put_u64(&work->parts, (uint64_t)weight);
}

static void names_wrapped(blockpage_work *work, const screendoc_part *part, uint32_t source) {
    core_buf_t *out = &work->parts;
    frame_put(out, ",'component':'Column'", work->key);
    names_weight(work, part->value);
    frame_put(out, ",'children':['~__", work->key);
    frame_put(out, "~__head','", part->name);
    frame_put(out, "~__", work->key);
    frame_put(out, "~__rows','", part->name);
    frame_put(out, "~__", work->key);
    frame_put(out, "~__more']}", part->name);
    names_around(work, part, source, true);
    names_around(work, part, source, false);
    frame_put(out, ",{'id':'~__", work->key);
    frame_put(out, "~__rows'", part->name);
    names_rest(work, part->value, "weight");
}

static bool names_plain(blockpage_work *work, const screendoc_part *part, uint32_t index) {
    core_str_t child = {0};
    if (!blockpage_part_plain(work, index)) return false;
    if (!json_get_str(json_obj_get(part->value, core_str_from_cstr("child")), &child)) return false;
    frame_put(&work->parts, ",'component':'Column'", work->key);
    names_weight(work, part->value);
    frame_put(&work->parts, ",'children':[", work->key);
    if (!blockpage_name_gone(work, child)) names_id(work, child);
    frame_put(&work->parts, "]}", work->key);
    return true;
}

static void names_nothing(blockpage_work *work, const screendoc_part *part) {
    if (part->button > 0) return;
    frame_put(&work->parts, ",{'id':", (core_str_t){0});
    names_id(work, part->name);
    frame_put(&work->parts, ",'component':'Column','children':[]}", (core_str_t){0});
}

static void names_part(blockpage_work *work, const screendoc_part *part, uint32_t index) {
    const screendoc *doc = work->block->doc;
    uint32_t source = frame_list_of(doc, part->value);
    frame_put(&work->parts, ",{'id':", (core_str_t){0});
    names_id(work, part->name);
    if (names_plain(work, part, index)) return;
    if (source < doc->source_count) names_wrapped(work, part, source);
    else names_rest(work, part->value, "id");
}

void blockpage_document(blockpage_work *work) {
    const screendoc *doc = work->block->doc;
    work->rename = (blockpage_rename){.out = &work->parts, .text = &work->text, .key = work->key, .broken = work->broken};
    for (uint32_t index = 0; index < doc->part_count && !work->broken; index++) {
        const screendoc_part *part = &doc->parts[index];
        if (blockpage_link_gone(work, part)) names_nothing(work, part);
        else if (part->spare) work->extra++;
        else names_part(work, part, index);
    }
}
