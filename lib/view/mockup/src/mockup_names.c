#include "lib/view/mockup/src/mockup_internal.h"

void mockup_put_label(const mockup_work *work, core_str_t name) {
    core_buf_t *words = &work->room->words;
    (void)core_buf_init(words, work->room->words_bytes, sizeof work->room->words_bytes);
    core_buf_put_char(words, 'm');
    core_buf_put_u64(words, work->variant);
    core_buf_put_char(words, '_');
    core_buf_put_str(words, name);
}

static bool names_link(mockup_work *work, uint32_t index, bool listed) {
    mockup_node *node = &work->room->page.nodes[index];
    if (node->parent != 0) return mockup_refuse(work, node->name, "stands at two places of the page");
    node->parent = work->self + 1;
    node->listed = listed;
    return true;
}

bool mockup_put_name(mockup_work *work, const json_value_t *value, bool listed) {
    core_str_t name = {0};
    uint32_t index;
    if (!json_get_str(value, &name)) return mockup_refuse(work, core_buf_str(&work->room->place), "must be the id of a part");
    index = mockup_find(&work->room->page, name);
    if (index == work->room->page.node_count) return mockup_refuse(work, name, "is not a part of this page");
    if (work->links && !names_link(work, index, listed)) return false;
    mockup_put_label(work, name);
    json_w_string(&work->room->writer, core_buf_str(&work->room->words));
    return true;
}

static void names_path(mockup_work *work, core_str_t path) {
    const mockup_page *page = &work->room->page;
    core_buf_t *words = &work->room->words;
    bool whole = path.len > 0 && path.ptr[0] == '/';
    (void)core_buf_init(words, work->room->words_bytes, sizeof work->room->words_bytes);
    if (whole || !page->nodes[work->self].in_list) {
        core_buf_put_str(words, mockup_str("/m"));
        core_buf_put_u64(words, work->variant);
        if (!whole && path.len > 0) core_buf_put_char(words, '/');
    }
    if (!whole || path.len > 1) core_buf_put_str(words, path);
    json_w_string(&work->room->writer, core_buf_str(words));
}

static bool names_template(mockup_work *work, const json_value_t *value) {
    json_writer_t *writer = &work->room->writer;
    core_str_t path = {0};
    const json_value_t *part = json_obj_get(value, mockup_str("componentId"));
    if (json_len(value) != 2 || !json_get_str(json_obj_get(value, mockup_str("path")), &path) || part == NULL) {
        return mockup_refuse(work, core_buf_str(&work->room->place), "must be ids, or path and componentId");
    }
    json_w_begin_object(writer);
    json_w_key(writer, mockup_str("path"));
    names_path(work, path);
    json_w_key(writer, mockup_str("componentId"));
    if (!mockup_put_name(work, part, true)) return false;
    json_w_end_object(writer);
    return true;
}

bool mockup_put_names(mockup_work *work, const json_value_t *value) {
    if (json_type(value) != JSON_ARRAY) return names_template(work, value);
    json_w_begin_array(&work->room->writer);
    for (size_t index = 0; index < json_len(value); index++) {
        if (!mockup_put_name(work, json_at(value, index), false)) return false;
    }
    json_w_end_array(&work->room->writer);
    return true;
}

bool mockup_put_bound(mockup_work *work, const json_value_t *value) {
    json_writer_t *writer = &work->room->writer;
    core_str_t path = {0};
    if (json_len(value) != 1 || !json_get_str(json_obj_get(value, mockup_str("@path")), &path)) {
        return mockup_refuse(work, core_buf_str(&work->room->place), "has an @path that is not one text alone");
    }
    json_w_begin_object(writer);
    json_w_key(writer, mockup_str("@path"));
    names_path(work, path);
    json_w_end_object(writer);
    return true;
}

static bool names_is_action(mockup_work *work, const json_value_t *value) {
    const json_value_t *event = json_obj_get(value, mockup_str("event"));
    core_str_t name = mockup_member(json_obj_get(value, mockup_str("functionCall")), "@call");
    if (json_len(value) != 1 || (event != NULL && mockup_member(event, "name").len == 0) || (event == NULL && name.len == 0)) {
        return mockup_refuse(work, core_buf_str(&work->room->place), "must be one event with a name or one functionCall");
    }
    return event != NULL || mockup_acts(name) || mockup_refuse(work, name, "is a function that a mockup cannot have");
}

bool mockup_put_action(mockup_work *work, const json_value_t *value) {
    json_writer_t *writer = &work->room->writer;
    if (!names_is_action(work, value)) return false;
    json_w_begin_object(writer);
    json_w_key(writer, mockup_str("event"));
    json_w_begin_object(writer);
    json_w_key(writer, mockup_str("name"));
    json_w_string(writer, mockup_str("mock.tap"));
    json_w_key(writer, mockup_str("context"));
    json_w_begin_object(writer);
    json_w_key(writer, mockup_str("screen"));
    json_w_string(writer, work->screen);
    json_w_key(writer, mockup_str("part"));
    mockup_put_label(work, work->part);
    json_w_string(writer, core_buf_str(&work->room->words));
    json_w_end_object(writer);
    json_w_end_object(writer);
    json_w_end_object(writer);
    return true;
}
