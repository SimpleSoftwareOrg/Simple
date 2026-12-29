#include "lib/view/screendoc/compute/src/screendoc_compute_internal.h"

enum { STANDS_OPEN = 0, STANDS_YES = 1, STANDS_NO = 2, STANDS_UNKNOWN = 3 };

static bool stands_called(const compute_node *node, const char *name) {
    return node->kind == COMPUTE_NODE_CALL && core_str_eq(core_str_from_cstr(node->function->name), core_str_from_cstr(name));
}

static bool stands_known(const json_value_t *value) {
    return value != NULL && json_type(value) != JSON_NULL;
}

static bool stands_in_row(const compute_node *node) {
    return node->kind == COMPUTE_NODE_PATH && !core_str_starts_with(node->text, core_str_from_cstr("/"));
}

static uint32_t stands_switch(const json_value_t *value) {
    bool is_on = false;
    if (!json_get_bool(value, &is_on)) return STANDS_OPEN;
    return is_on ? STANDS_YES : STANDS_NO;
}

static bool stands_whole(core_str_t number) {
    for (size_t index = number.len > 1 && number.ptr[0] == '-' ? 1 : 0; index < number.len; index++) {
        if (number.ptr[index] < '0' || number.ptr[index] > '9') return false;
    }
    return number.len > 0;
}

static uint32_t stands_switched(const json_value_t *value, const json_value_t *written) {
    uint32_t one = stands_switch(value);
    uint32_t other = stands_switch(written);
    if (one == STANDS_OPEN || other == STANDS_OPEN) return STANDS_OPEN;
    return one == other ? STANDS_YES : STANDS_NO;
}

static uint32_t stands_same(const json_value_t *value, const compute_node *written) {
    core_str_t text = {0};
    if (!stands_known(value)) return STANDS_UNKNOWN;
    if (written->kind == COMPUTE_NODE_SWITCH) return stands_switched(value, written->json);
    bool words = written->kind == COMPUTE_NODE_TEXT && json_get_str(value, &text);
    bool digits = written->kind == COMPUTE_NODE_NUMBER && json_number_text(value, &text) && stands_whole(text) && stands_whole(written->text);
    if (!words && !digits) return STANDS_OPEN;
    return core_str_eq(text, written->text) ? STANDS_YES : STANDS_NO;
}

static uint32_t stands_equal(const compute_job *job, const json_value_t *row, uint32_t call) {
    const compute_node *one = compute_child(job, call, "a");
    const compute_node *other = compute_child(job, call, "b");
    if (stands_in_row(one)) return stands_same(json_obj_get(row, one->text), other);
    return stands_in_row(other) ? stands_same(json_obj_get(row, other->text), one) : (uint32_t)STANDS_OPEN;
}

static uint32_t stands_required(const compute_job *job, const json_value_t *row, uint32_t call) {
    const compute_node *node = compute_child(job, call, "value");
    core_str_t text = {0};
    if (!stands_in_row(node)) return STANDS_OPEN;
    const json_value_t *value = json_obj_get(row, node->text);
    bool empty = !stands_known(value) || (json_get_str(value, &text) && text.len == 0) || (json_type(value) == JSON_ARRAY && json_len(value) == 0);
    return empty ? STANDS_NO : STANDS_YES;
}

static uint32_t stands_group(const compute_job *job, uint32_t call, uint32_t deciding) {
    uint32_t series = (uint32_t)(compute_child(job, call, "values") - job->work->nodes);
    uint32_t stands = deciding == STANDS_YES ? STANDS_NO : STANDS_YES;
    for (uint32_t index = series + 1; index < job->work->count; index++) {
        const compute_node *node = &job->work->nodes[index];
        if (node->parent != series) continue;
        if (node->stands == deciding) return deciding;
        if (node->stands == STANDS_OPEN) stands = STANDS_OPEN;
        if (node->stands == STANDS_UNKNOWN && stands != STANDS_OPEN) stands = STANDS_UNKNOWN;
    }
    return stands;
}

static uint32_t stands_not(uint32_t inner) {
    if (inner == STANDS_OPEN) return STANDS_OPEN;
    return inner == STANDS_YES ? STANDS_NO : STANDS_YES;
}

static uint32_t stands_call(const compute_job *job, const json_value_t *row, uint32_t place) {
    const compute_node *node = &job->work->nodes[place];
    if (stands_called(node, "and")) return stands_group(job, place, STANDS_NO);
    if (stands_called(node, "or")) return stands_group(job, place, STANDS_YES);
    if (stands_called(node, "not")) return stands_not(compute_child(job, place, "value")->stands);
    if (stands_called(node, "required")) return stands_required(job, row, place);
    return stands_called(node, "juiEqual") ? stands_equal(job, row, place) : (uint32_t)STANDS_OPEN;
}

static uint32_t stands_node(const compute_job *job, const json_value_t *row, uint32_t place) {
    const compute_node *node = &job->work->nodes[place];
    if (node->kind == COMPUTE_NODE_SWITCH) return stands_switch(node->json);
    if (!stands_in_row(node)) return stands_call(job, row, place);
    const json_value_t *value = json_obj_get(row, node->text);
    return stands_known(value) ? stands_switch(value) : (uint32_t)STANDS_UNKNOWN;
}

bool screendoc_hidden(const screendoc *doc, const json_value_t *given, const json_value_t *row) {
    const compute_job job = {.work = doc->compute};
    if (row == NULL || given == NULL || !compute_tree(&job, given)) return false;
    for (uint32_t left = job.work->count; left > 0; left--) job.work->nodes[left - 1].stands = stands_node(&job, row, left - 1);
    return job.work->nodes[0].stands == STANDS_NO || job.work->nodes[0].stands == STANDS_UNKNOWN;
}
