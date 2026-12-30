#include "lib/view/screendiff/src/screendiff_internal.h"

static void label_add(diff_tree *tree, core_str_t name) {
    if (name.len == 0 || tree->count == DIFF_PLACES) return;
    for (uint32_t index = 0; index < tree->count; index++) {
        if (core_str_eq(tree->names[index], name)) return;
    }
    tree->names[tree->count] = name;
    tree->count++;
}

bool diff_child(const json_value_t *part, size_t index, core_str_t *name) {
    static const char *const single[] = {"child", "trigger", "content"};
    size_t alone = sizeof single / sizeof single[0];
    const json_value_t *children = diff_get(part, "children");
    if (index < alone) *name = diff_text(part, single[index]);
    else if (index == alone) *name = diff_text(children, "componentId");
    else if (json_type(children) != JSON_ARRAY || index - alone > json_len(children)) return false;
    else *name = diff_string(json_at(children, index - alone - 1));
    return true;
}

static void label_inside(diff_tree *tree, const json_value_t *part) {
    core_str_t name = {0};
    for (size_t index = 0; diff_child(part, index, &name); index++) label_add(tree, name);
}

const json_value_t *diff_tree_part(const diff_tree *tree, uint32_t index) {
    const json_value_t *part = diff_named(tree->list, "id", tree->names[index]);
    return part == NULL ? diff_named(tree->base, "id", tree->names[index]) : part;
}

void diff_tree_walk(diff_tree *tree, const json_value_t *part) {
    tree->count = 0;
    label_inside(tree, part);
    for (uint32_t index = 0; index < tree->count; index++) label_inside(tree, diff_tree_part(tree, index));
}

static diff_label label_own(const json_value_t *part) {
    const json_value_t *text = diff_get(part, "text");
    const diff_label label = {.part = part, .words = diff_string(text), .computed = json_type(text) == JSON_OBJECT};
    return label.computed || label.words.len > 0 ? label : (diff_label){0};
}

diff_label diff_label_of(const diff_tree *tree, const json_value_t *part) {
    diff_label label = label_own(part);
    for (uint32_t index = 0; label.part == NULL && index < tree->count; index++) label = label_own(diff_tree_part(tree, index));
    if (label.words.len == 0) label.words = diff_text(diff_get(part, "@accessibility"), "label");
    return label;
}

static const char *label_noun(const json_value_t *part) {
    static const char *const nouns[][2] = {{"Text", "a text"}, {"Button", "a button"}, {"Icon", "a sign"}, {"Calendar", "a calendar"}};
    core_str_t component = diff_text(part, "component");
    for (uint32_t index = 0; index < sizeof nouns / sizeof nouns[0]; index++) {
        if (core_str_eq(component, core_str_from_cstr(nouns[index][0]))) return nouns[index][1];
    }
    return NULL;
}

const char *diff_noun(const diff_tree *tree, const json_value_t *part) {
    const char *noun = diff_get(part, "action") == NULL ? label_noun(part) : "a button";
    for (uint32_t index = 0; noun == NULL && index < tree->count; index++) noun = label_noun(diff_tree_part(tree, index));
    return noun == NULL ? "a part" : noun;
}
