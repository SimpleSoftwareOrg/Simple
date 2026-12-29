#include "lib/view/screendoc/compute/src/screendoc_compute_internal.h"

enum {
    SIZED_PAGE = 24,
    SIZED_TOTAL = 20,
    SIZED_ANSWER = 5,
    SIZED_GROUP = 3,
    SIZED_AROUND = 12,
    SIZED_DECIMALS = 3,
    SIZED_DIVIDED = 9,
    SIZED_NAME = 10,
    SIZED_SHORT = 4,
    SIZED_POWER = 20
};

core_str_t screendoc_value_words(const json_value_t *row, core_str_t path) {
    const json_value_t *value = json_obj_get(row, path);
    core_str_t words = {0};
    bool state = false;
    if (json_get_bool(value, &state)) return core_str_from_cstr(state ? "true" : "false");
    return json_get_str(value, &words) || json_number_text(value, &words) ? words : (core_str_t){0};
}

static screendoc_bound sized_text(core_str_t text) {
    screendoc_bound bound = {.bytes = text.len};
    for (size_t index = 0; index < text.len; index++) bound.breaks += text.ptr[index] == '\n' ? 1 : 0;
    return bound;
}

static screendoc_bound sized_written(size_t bytes) {
    return (screendoc_bound){.bytes = bytes, .copied = bytes};
}

static screendoc_bound sized_number_text(core_str_t text) {
    bool power = core_str_find(text, core_str_from_cstr("e")) < text.len || core_str_find(text, core_str_from_cstr("E")) < text.len;
    return sized_written(text.len + (power ? SIZED_POWER : 0));
}

static screendoc_bound sized_path(const json_value_t *row, core_str_t path) {
    core_str_t words = screendoc_value_words(row, path);
    if (json_type(json_obj_get(row, path)) == JSON_NUMBER) return sized_number_text(words);
    if (words.ptr != NULL) return sized_text(words);
    return sized_written(core_str_starts_with(path, core_str_from_cstr("/")) ? SIZED_PAGE : 0);
}

static screendoc_bound sized_longer(screendoc_bound one, screendoc_bound other) {
    return (screendoc_bound){.bytes = one.bytes > other.bytes ? one.bytes : other.bytes,
                             .breaks = one.breaks > other.breaks ? one.breaks : other.breaks,
                             .copied = one.copied > other.copied ? one.copied : other.copied};
}

static screendoc_bound sized_children(const screendoc_compute *work, uint32_t parent, bool all) {
    screendoc_bound sum = {0};
    for (uint32_t index = parent + 1; index < work->count; index++) {
        const compute_node *node = &work->nodes[index];
        if (node->parent != parent) continue;
        screendoc_bound more = {.bytes = sum.bytes + node->bound.bytes, .breaks = sum.breaks + node->bound.breaks, .copied = sum.copied + node->bound.copied};
        sum = all ? more : sized_longer(sum, node->bound);
    }
    return sum;
}

static screendoc_bound sized_joined(const screendoc_compute *work, uint32_t call) {
    screendoc_bound sum = sized_children(work, call, true);
    core_str_t left = work->nodes[call].text;
    screendoc_piece piece;
    size_t pieces = 0;
    size_t beside = 0;
    if (left.ptr == NULL) return sum;
    while (screendoc_piece_next(&left, &piece)) {
        screendoc_bound words = sized_text(piece.words);
        pieces += piece.bound ? 1 : 0;
        beside += words.bytes;
        sum.breaks += words.breaks;
    }
    sum.bytes += beside;
    if (pieces != 1 || beside > 0) sum.copied = sum.bytes;
    return sum;
}

static size_t sized_decimals(const compute_job *job, uint32_t call, size_t otherwise) {
    const compute_node *given = compute_child(job, call, "decimals");
    return given == NULL || given->text.len != 1 ? otherwise : (size_t)(given->text.ptr[0] - '0');
}

static size_t sized_number(const compute_job *job, uint32_t call) {
    size_t digits = compute_child(job, call, "value")->bound.bytes;
    return digits == 0 ? 0 : digits + digits / SIZED_GROUP + SIZED_AROUND + sized_decimals(job, call, SIZED_DECIMALS);
}

static bool sized_letter(char letter) {
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}

static size_t sized_run(char letter, size_t run) {
    if (!sized_letter(letter)) return run;
    if (run >= SIZED_SHORT) return run > SIZED_NAME ? run : SIZED_NAME;
    return SIZED_SHORT;
}

static size_t sized_date(core_str_t format) {
    size_t bytes = 0;
    size_t start = 0;
    for (size_t index = 1; index <= format.len; index++) {
        if (index < format.len && format.ptr[index] == format.ptr[start]) continue;
        bytes += sized_run(format.ptr[start], index - start);
        start = index;
    }
    return bytes;
}

static screendoc_bound sized_call(const compute_job *job, uint32_t call) {
    const screendoc_compute *work = job->work;
    uint32_t size = work->nodes[call].function->size;
    if (size == COMPUTE_SIZE_JOINED) return sized_joined(work, call);
    if (size == COMPUTE_SIZE_LONGEST) return sized_children(work, call, false);
    if (size == COMPUTE_SIZE_NUMBER) return sized_written(sized_number(job, call));
    if (size == COMPUTE_SIZE_DATE) return sized_written(sized_date(compute_child(job, call, "format")->text));
    if (size == COMPUTE_SIZE_SUM) return sized_written(sized_children(work, call, false).bytes + 1);
    if (size == COMPUTE_SIZE_TIMES) return sized_written(sized_children(work, call, true).bytes);
    if (size == COMPUTE_SIZE_PART) return sized_written(sized_children(work, call, true).bytes + SIZED_DIVIDED);
    return sized_written(size == COMPUTE_SIZE_TOTAL ? SIZED_TOTAL : SIZED_ANSWER);
}

static screendoc_bound sized_node(const compute_job *job, const json_value_t *row, uint32_t place) {
    const compute_node *node = &job->work->nodes[place];
    if (node->kind == COMPUTE_NODE_CALL) return sized_call(job, place);
    if (node->kind == COMPUTE_NODE_PATH) return sized_path(row, node->text);
    if (node->kind == COMPUTE_NODE_TEXT) return sized_text(node->text);
    if (node->kind == COMPUTE_NODE_NUMBER) return sized_number_text(node->text);
    return node->kind == COMPUTE_NODE_SWITCH ? sized_written(SIZED_ANSWER) : sized_children(job->work, place, false);
}

static screendoc_bound sized_tree(const compute_job *job, const json_value_t *row, bool read) {
    if (!read) return sized_written(SCREENDOC_WORDS_MAX);
    for (uint32_t left = job->work->count; left > 0; left--) job->work->nodes[left - 1].bound = sized_node(job, row, left - 1);
    return job->work->nodes[0].bound;
}

screendoc_bound screendoc_call_bound(const screendoc *doc, const json_value_t *call, const json_value_t *row) {
    const compute_job job = {.work = doc->compute};
    return sized_tree(&job, row, compute_tree(&job, call));
}

screendoc_bound screendoc_inline_bound(const screendoc *doc, core_str_t expression, const json_value_t *row) {
    const compute_job job = {.work = doc->compute};
    job.work->count = 0;
    compute_node *top = compute_add(&job, (compute_node){.name = core_str_from_cstr(""), .kind = COMPUTE_NODE_CALL});
    if (top != NULL) top->function = compute_functions;
    return sized_tree(&job, row, top != NULL && compute_expression(&job, expression, 0));
}
