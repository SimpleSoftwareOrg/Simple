#include "lib/view/mockup/src/mockup_internal.h"

typedef enum { PUT_KNOWN = 0, PUT_FREE, PUT_CALL } put_form;

enum { PUT_PATTERN_MAX = 40 };

static core_str_t put_place(const mockup_work *work) {
    return core_buf_str(&work->room->place);
}

static uint32_t put_component(const mockup_work *work) {
    return work->room->page.nodes[work->self].component;
}

static bool put_scalar(mockup_work *work, const json_value_t *value) {
    json_writer_t *writer = &work->room->writer;
    core_str_t text = {0};
    bool yes = false;
    if (json_get_str(value, &text)) json_w_string(writer, text);
    else if (json_number_text(value, &text)) json_w_number_text(writer, text);
    else if (json_get_bool(value, &yes)) json_w_bool(writer, yes);
    else json_w_null(writer);
    return true;
}

static bool put_open(mockup_work *work, const json_value_t *value, put_form form) {
    mockup_room *room = work->room;
    if (work->depth == MOCKUP_DEPTH_MAX) return mockup_refuse(work, put_place(work), "is too deep");
    room->frames[work->depth] = (mockup_frame){.json = value, .place = core_buf_len(&room->place), .form = form};
    work->depth++;
    if (json_type(value) == JSON_ARRAY) json_w_begin_array(&room->writer);
    else json_w_begin_object(&room->writer);
    return true;
}

static void put_close(mockup_work *work) {
    work->depth--;
    if (json_type(work->room->frames[work->depth].json) == JSON_ARRAY) json_w_end_array(&work->room->writer);
    else json_w_end_object(&work->room->writer);
}

static bool put_is_open(const json_value_t *value) {
    return json_type(value) == JSON_ARRAY || json_type(value) == JSON_OBJECT;
}

static bool put_is_bound(const json_value_t *value) {
    return json_obj_get(value, mockup_str("@path")) != NULL || json_obj_get(value, mockup_str("@call")) != NULL;
}

static bool put_call(mockup_work *work, const json_value_t *value) {
    core_str_t name = mockup_member(value, "@call");
    if (!mockup_computes(name)) return mockup_refuse(work, name, "is not a function that only computes");
    return put_open(work, value, PUT_CALL);
}

static bool put_free(mockup_work *work, const json_value_t *value) {
    if (!put_is_open(value)) return put_scalar(work, value);
    if (json_obj_get(value, mockup_str("@path")) != NULL) return mockup_put_bound(work, value);
    if (json_obj_get(value, mockup_str("@call")) != NULL) return put_call(work, value);
    return put_open(work, value, PUT_FREE);
}

static bool put_reference(mockup_work *work, uint32_t kind, const json_value_t *value) {
    if (kind == MOCKUP_PART) return mockup_put_name(work, value, false);
    return kind == MOCKUP_PARTS ? mockup_put_names(work, value) : mockup_put_action(work, value);
}

static bool put_has_inner(const mockup_work *work, const json_value_t *value) {
    const char *mark = json_type(value) == JSON_ARRAY ? "[]" : ".";
    return put_is_open(value) && mockup_inside(put_component(work), put_place(work), mark);
}

static bool put_known(mockup_work *work, const json_value_t *value) {
    core_str_t place = put_place(work);
    uint32_t kind = mockup_kind_at(put_component(work), place);
    bool bound = kind == MOCKUP_BOUND && put_is_bound(value);
    if (kind != 0 && kind <= MOCKUP_ACTION) return put_reference(work, kind, value);
    if (!bound && put_has_inner(work, value)) return put_open(work, value, PUT_KNOWN);
    if (kind == MOCKUP_BOUND) return put_free(work, value);
    if (kind == MOCKUP_PLAIN && !put_is_open(value)) return put_scalar(work, value);
    return mockup_refuse(work, place, "is not known here");
}

static bool put_arguments(mockup_work *work, const json_value_t *value) {
    mockup_frame *frames = work->room->frames;
    core_str_t name = mockup_member(frames[work->depth - 1].json, "@call");
    if (!put_open(work, value, PUT_FREE)) return false;
    frames[work->depth - 1].template = mockup_is(name, "formatString");
    return true;
}

static bool put_member(mockup_work *work, core_str_t key, const json_value_t *value) {
    if (mockup_is(key, "@call")) return put_scalar(work, value);
    if (mockup_is(key, "args") && json_type(value) == JSON_OBJECT) return put_arguments(work, value);
    if (mockup_is(key, "catalogId") && !put_is_open(value)) {
        core_str_t name = {0};
        (void)json_get_str(value, &name);
        return mockup_known_catalog(name) ? put_scalar(work, value) : mockup_refuse(work, name, "is not a known catalog");
    }
    return mockup_refuse(work, key, "is not known in a call");
}

static bool put_add_name(mockup_work *work, core_str_t key) {
    core_buf_t *place = &work->room->place;
    bool plain = core_str_find(key, mockup_str(".")) == CORE_NPOS && core_str_find(key, mockup_str("[")) == CORE_NPOS;
    core_buf_put_str(place, key);
    return (plain && !core_buf_overflow(place)) || mockup_refuse(work, key, "is not known here");
}

static bool put_inner(mockup_work *work, const mockup_frame *frame, core_str_t key, const json_value_t *value) {
    core_buf_put_str(&work->room->place, mockup_str(json_type(frame->json) == JSON_ARRAY ? "[]" : "."));
    return put_add_name(work, key) && put_known(work, value);
}

static bool put_next(mockup_work *work, const mockup_frame *frame, const json_value_t *value) {
    core_str_t key = json_key_at(frame->json, frame->next - 1);
    if (frame->form == PUT_KNOWN) return put_inner(work, frame, key, value);
    if (frame->form == PUT_CALL) return put_member(work, key, value);
    if (key.len > 0 && key.ptr[0] == '@') return mockup_refuse(work, key, "is not known here");
    if (frame->template && mockup_is(key, "value")) return mockup_put_template(work, value);
    return put_free(work, value);
}

static bool put_step(mockup_work *work) {
    mockup_frame *frame = &work->room->frames[work->depth - 1];
    const json_value_t *value = json_at(frame->json, frame->next);
    if (value == NULL) {
        put_close(work);
        return true;
    }
    if (json_type(frame->json) == JSON_OBJECT) json_w_key(&work->room->writer, json_key_at(frame->json, frame->next));
    core_buf_truncate(&work->room->place, frame->place);
    frame->next++;
    return put_next(work, frame, value);
}

static bool put_is_pattern(const json_value_t *value) {
    core_str_t text = {0};
    (void)json_get_str(value, &text);
    return text.len <= PUT_PATTERN_MAX && core_str_starts_with(text, mockup_str("pattern:"));
}

static bool put_allowed(mockup_work *work, core_str_t key, const json_value_t *value) {
    core_str_t text = {0};
    (void)json_get_str(value, &text);
    if ((mockup_is(key, "url") || mockup_is(key, "posterUrl")) && !put_is_pattern(value)) {
        return mockup_refuse(work, key, "must be written out as pattern:NAME, nothing is loaded from outside");
    }
    if (mockup_is(key, "variant") && mockup_is(text, "obscured")) return mockup_refuse(work, key, "is a field for a secret");
    return true;
}

static bool put_begin(mockup_work *work, core_str_t key) {
    mockup_room *room = work->room;
    work->depth = 0;
    if (!core_buf_init(&room->json, room->json_bytes, sizeof room->json_bytes) || !json_w_init(&room->writer, &room->json) ||
        !core_buf_init(&room->place, room->place_bytes, sizeof room->place_bytes)) return false;
    return put_add_name(work, key);
}

bool mockup_put_property(mockup_work *work, core_str_t key, const json_value_t *value) {
    mockup_room *room = work->room;
    if (!put_allowed(work, key, value) || !put_begin(work, key) || !put_known(work, value)) return false;
    while (work->depth > 0) {
        if (!put_step(work)) return false;
    }
    return json_w_done(&room->writer) || mockup_refuse(work, key, "is too large");
}
