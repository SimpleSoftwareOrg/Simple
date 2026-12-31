#include "lib/fmt/jdom/src/internal.h"

static bool is_container(const json_value_t *v) { return v->type == JSON_OBJECT || v->type == JSON_ARRAY; }

static void emit_value(json_writer_t *w, const json_value_t *v) {
    switch (v->type) {
    case JSON_OBJECT: json_w_begin_object(w); break;
    case JSON_ARRAY: json_w_begin_array(w); break;
    case JSON_STRING: json_w_string(w, (core_str_t){v->str, v->len}); break;
    case JSON_NUMBER: json_w_number_text(w, (core_str_t){v->str, v->len}); break;
    case JSON_BOOL: json_w_bool(w, v->b); break;
    default: json_w_null(w); break;
    }
}

/* Emits v (its key first when it is a member) and, for a container, its opening bracket.
 * Returns true if v is a non-empty container to descend into. */
static bool emit_open(json_writer_t *w, const json_value_t *v, bool member) {
    if (member) {
        json_w_key(w, v->key);
    }
    emit_value(w, v);
    return is_container(v) && v->len > 0;
}

static void emit_close(json_writer_t *w, const json_value_t *v) {
    if (v->type == JSON_OBJECT) {
        json_w_end_object(w);
    } else {
        json_w_end_array(w);
    }
}

static bool is_member(const json_value_t *v, const json_value_t *top) {
    return v != top && v->parent != NULL && v->parent->type == JSON_OBJECT;
}

static const json_value_t *leave_node(json_writer_t *w, const json_value_t *cur, const json_value_t *top, bool *down) {
    if (is_container(cur)) {
        emit_close(w, cur);
    }
    if (cur == top) {
        return NULL;
    }
    *down = cur->next != NULL;
    return *down ? cur->next : cur->parent;
}

bool json_write(core_buf_t *b, const json_value_t *top) {
    json_writer_t w;
    const json_value_t *cur = top;
    bool down = true;
    if (top == NULL || !json_w_init(&w, b)) {
        return false;
    }
    while (cur != NULL) {
        if (down && emit_open(&w, cur, is_member(cur, top))) {
            cur = cur->items[0];
            continue;
        }
        cur = leave_node(&w, cur, top, &down);
    }
    return json_w_done(&w);
}
