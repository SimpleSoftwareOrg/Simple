#include "lib/view/blockpage/src/blockpage_internal.h"

static void names_id(blockpage_work *work, core_str_t name) {
    frame_put(&work->parts, "'~__", work->key);
    core_buf_put_str(&work->parts, name);
    core_buf_put_char(&work->parts, '"');
}

static void names_list(blockpage_work *work, const json_value_t *children) {
    if (json_type(children) == JSON_OBJECT) {
        frame_put(&work->parts, "{'path':", (core_str_t){0});
        blockpage_rename_path(&work->rename, frame_key(children, "path"));
        frame_put(&work->parts, ",'componentId':", (core_str_t){0});
        names_id(work, screendoc_form_named(work->block->doc, frame_key(children, "componentId")));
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

static bool names_lists(const blockpage_work *work, uint32_t source, uint32_t first, uint32_t end) {
    const screendoc *doc = work->block->doc;
    for (uint32_t index = first; index < end; index++) {
        const screendoc_part *part = &doc->parts[index];
        if (!part->spare && frame_list_of(doc, part->value) == source && !blockpage_link_gone(work, part)) return true;
    }
    return false;
}

static void names_wrapped(blockpage_work *work, uint32_t index, uint32_t source) {
    const screendoc *doc = work->block->doc;
    const json_value_t *part = doc->parts[index].value;
    const blockpage_put_list list = {.key = work->key, .part = doc->parts[index].name, .source = doc->sources[source].name,
                                     .head = !names_lists(work, source, 0, index), .more = !names_lists(work, source, index + 1, doc->part_count)};
    frame_put(&work->parts, ",'component':'Column'", work->key);
    blockpage_put_weight(&work->parts, part);
    blockpage_put_wrap(&work->parts, &list);
    names_rest(work, part, "weight");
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
    const screenchart chart = {.doc = doc, .part = part, .key = work->key,
                               .classes_left_out = work->build->page.classes_left_out, .told = work->build->page.charts_told};
    uint32_t source = frame_list_of(doc, part->value);
    if (screenchart_parts(&chart, &work->parts, &work->text)) return;
    frame_put(&work->parts, ",{'id':", (core_str_t){0});
    names_id(work, part->name);
    if (names_plain(work, part, index)) return;
    if (source < doc->source_count) names_wrapped(work, index, source);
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
