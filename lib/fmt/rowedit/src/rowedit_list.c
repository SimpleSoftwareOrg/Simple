#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "lib/fmt/rowedit/src/rowedit_plan.h"

typedef struct rowedit_item {
    size_t start;
    size_t end;
    size_t behind;
} rowedit_item;

typedef struct rowedit_view {
    size_t open;
    size_t close;
    size_t count;
    rowedit_item last;
    rowedit_item found;
} rowedit_view;

static size_t rowedit_quote_end(core_str_t text, size_t at) {
    char quote = text.ptr[at];
    for (size_t place = at + 1u; place < text.len && text.ptr[place] != '\n'; place++) {
        if (text.ptr[place] == quote) {
            return place + 1u;
        }
        if (quote == '"' && text.ptr[place] == '\\') {
            place++;
        }
    }
    return 0u;
}

static size_t rowedit_comment_end(core_str_t text, size_t at) {
    while (at < text.len && text.ptr[at] != '\n') {
        at++;
    }
    return at;
}

static size_t rowedit_token_end(core_str_t text, size_t at) {
    char byte = text.ptr[at];
    if (byte == '"' || byte == '\'') {
        return rowedit_quote_end(text, at);
    }
    return byte == '#' ? rowedit_comment_end(text, at) : at + 1u;
}

static size_t rowedit_value_end(core_str_t text, size_t at) {
    size_t depth = 0;
    do {
        char byte = text.ptr[at];
        size_t end = rowedit_token_end(text, at);
        if (end == 0u) {
            return 0u;
        }
        if (byte == '[' || byte == '{') {
            depth++;
        } else if ((byte == ']' || byte == '}') && depth > 0u) {
            depth--;
        }
        at = end;
    } while (depth > 0u && at < text.len);
    return depth == 0u ? at : 0u;
}

static bool rowedit_is_space(char byte) {
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r';
}

static bool rowedit_next_item(core_str_t text, size_t at, rowedit_item *item) {
    *item = (rowedit_item){at, at, at};
    while (at < text.len && text.ptr[at] != ',' && text.ptr[at] != ']') {
        bool value = !rowedit_is_space(text.ptr[at]) && text.ptr[at] != '#';
        size_t end = value ? rowedit_value_end(text, at) : rowedit_token_end(text, at);
        if (end == 0u) {
            return false;
        }
        if (value) {
            item->start = item->start == item->end ? at : item->start;
            item->end = end;
        }
        at = end;
    }
    item->behind = at;
    return at < text.len;
}

bool rowedit_element_valid(core_str_t element) {
    static const char first[] = "\"'{";
    return memchr(first, element.ptr[0], sizeof first - 1u) != NULL &&
           rowedit_comment_end(element, 0u) == element.len && rowedit_value_end(element, 0u) == element.len;
}

static core_str_t rowedit_behind_word(core_str_t line, core_str_t word) {
    core_str_t rest = core_str_trim(line);
    return core_str_starts_with(rest, word) ? core_str_trim(rowedit_part(rest, word.len, rest.len))
                                            : (core_str_t){NULL, 0u};
}

static size_t rowedit_find_lists(core_str_t text, core_str_t key, size_t *open) {
    core_str_t rest = text;
    core_str_t line;
    size_t count = 0;
    while (rest.len > 0u) {
        (void)core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest);
        line = rowedit_behind_word(rowedit_behind_word(line, key), core_str_from_cstr("="));
        if (core_str_starts_with(line, core_str_from_cstr("["))) {
            *open = (size_t)(line.ptr - text.ptr) + 1u;
            count++;
        }
    }
    return count;
}

static bool rowedit_read_list(core_str_t text, core_str_t element, rowedit_view *view) {
    rowedit_item item = {0};
    view->last = (rowedit_item){view->open, view->open, view->open};
    for (size_t at = view->open; rowedit_next_item(text, at, &item); at = item.behind + 1u) {
        view->last = item.start < item.end ? item : view->last;
        if (core_str_eq(rowedit_part(text, item.start, item.end), element)) {
            view->found = item;
            view->count++;
        }
        if (text.ptr[item.behind] == ']') {
            view->close = item.behind;
            return true;
        }
    }
    return false;
}

static core_str_t rowedit_indent(core_str_t text, size_t place) {
    size_t begin = place;
    size_t end;
    while (begin > 0u && text.ptr[begin - 1u] != '\n') {
        begin--;
    }
    end = rowedit_forward(text, begin);
    return end > begin ? rowedit_part(text, begin, end) : core_str_from_cstr("    ");
}

static void rowedit_plan_add(core_str_t text, const rowedit_view *view, core_str_t element, rowedit_plan *plan) {
    size_t line = rowedit_back(text, view->close, view->last.end);
    bool alone = line > view->last.end && text.ptr[line - 1u] == '\n';
    bool comma = view->last.start == view->last.end || text.ptr[view->last.behind] == ',';
    plan->from = view->last.end;
    plan->to = alone ? line : view->close;
    plan->piece[0] = core_str_from_cstr(comma ? "" : ",");
    plan->piece[1] = rowedit_part(text, view->last.end, line);
    plan->piece[2] = core_str_from_cstr(alone ? "" : "\n");
    plan->piece[3] = rowedit_indent(text, view->last.start);
    plan->piece[4] = element;
    plan->piece[5] = core_str_from_cstr(",\n");
}

static void rowedit_plan_take(core_str_t text, const rowedit_view *view, rowedit_plan *plan) {
    bool comma = text.ptr[view->found.behind] == ',';
    size_t back = rowedit_back(text, view->found.start, view->open);
    plan->from = view->found.start;
    plan->to = rowedit_forward(text, comma ? view->found.behind + 1u : view->found.end);
    if (text.ptr[back - 1u] == '\n' && text.ptr[plan->to] == '\n') {
        plan->from = back;
        plan->to++;
    } else if (!comma) {
        plan->from = back;
    }
}

rowedit_answer rowedit_plan_list(core_str_t text, const rowedit_row *row, rowedit_plan *plan) {
    core_str_t element = row->kind == ROWEDIT_LIST ? row->new_text : row->old_text;
    rowedit_view view = {0};
    size_t lists = rowedit_find_lists(text, row->key, &view.open);
    if (lists != 1u) {
        return (rowedit_answer){ROWEDIT_NOT_ONE_LIST, lists};
    }
    if (!rowedit_read_list(text, element, &view)) {
        return (rowedit_answer){ROWEDIT_OPEN_LIST, lists};
    }
    if (row->kind == ROWEDIT_LIST && view.count == 0u) {
        rowedit_plan_add(text, &view, element, plan);
        return (rowedit_answer){ROWEDIT_CHANGED, 0u};
    }
    if (row->kind == ROWEDIT_DROP && view.count == 1u) {
        rowedit_plan_take(text, &view, plan);
        return (rowedit_answer){ROWEDIT_CHANGED, 1u};
    }
    return (rowedit_answer){row->kind == ROWEDIT_DROP && view.count > 1u ? ROWEDIT_NOT_ONCE : ROWEDIT_SAME, view.count};
}
