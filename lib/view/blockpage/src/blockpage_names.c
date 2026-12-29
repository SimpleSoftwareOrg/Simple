#include "lib/view/blockpage/src/blockpage_internal.h"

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
    } else if (blockpage_put_child(key) && json_get_str(value, &name)) {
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

static void names_wrapped(blockpage_work *work, const screendoc_part *part, uint32_t source) {
    core_buf_t *out = &work->parts;
    frame_put(out, ",'component':'Column'", work->key);
    blockpage_put_weight(&work->parts, part->value);
    frame_put(out, ",'children':['~__", work->key);
    frame_put(out, "~__head','", part->name);
    frame_put(out, "~__", work->key);
    frame_put(out, "~__rows','", part->name);
    frame_put(out, "~__", work->key);
    frame_put(out, "~__more']}", part->name);
    const blockpage_put_list list = {.key = work->key, .part = part->name, .source = work->block->doc->sources[source].name};
    blockpage_put_around(out, &list, true);
    blockpage_put_around(out, &list, false);
    frame_put(out, ",{'id':'~__", work->key);
    frame_put(out, "~__rows'", part->name);
    names_rest(work, part->value, "weight");
}

static bool names_plain(blockpage_work *work, const screendoc_part *part, uint32_t index) {
    core_str_t child = {0};
    if (!blockpage_part_plain(work, index)) return false;
    if (!json_get_str(json_obj_get(part->value, core_str_from_cstr("child")), &child)) return false;
    frame_put(&work->parts, ",'component':'Column'", work->key);
    blockpage_put_weight(&work->parts, part->value);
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
