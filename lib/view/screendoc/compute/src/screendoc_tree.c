#include <string.h>

#include "lib/view/screendoc/compute/src/screendoc_compute_internal.h"

void compute_tell(const compute_job *job, const char *words) {
    job->work->broken = true;
    if (job->spot != NULL) screendoc_say(job->spot->judge, job->spot->where, words);
}

void compute_tell_named(const compute_job *job, screendoc_reason reason) {
    job->work->broken = true;
    if (reason.given.ptr == NULL) reason.given = core_str_from_cstr("");
    if (job->spot != NULL) screendoc_refuse(job->spot->judge, job->spot->where, &reason);
}

bool compute_only(const compute_job *job, const json_value_t *given, screendoc_names names) {
    return job->spot == NULL || screendoc_only(job->spot->judge, job->spot->where, given, names);
}

static void tree_literal(const compute_job *job, core_str_t text) {
    if (job->spot != NULL) screendoc_literal(job->spot->judge, job->spot->where, text);
}

compute_node *compute_add(const compute_job *job, uint32_t parent, core_str_t name) {
    screendoc_compute *work = job->work;
    if (work->count == SCREENDOC_NODES_MAX) {
        if (!work->broken) compute_tell(job, "holds more than 128 values, paths and functions. Give this calculation to two parts, or let the read do it.");
        return NULL;
    }
    compute_node *place = &work->nodes[work->count];
    memset(place, 0, sizeof *place);
    place->name = name;
    place->parent = parent;
    place->place = work->count;
    work->count++;
    return place;
}

compute_node *compute_child(const compute_job *job, uint32_t parent, const char *name) {
    for (uint32_t index = parent + 1; index < job->work->count; index++) {
        compute_node *node = &job->work->nodes[index];
        if (node->parent == parent && core_str_eq(node->name, core_str_from_cstr(name))) return node;
    }
    return NULL;
}

static bool tree_pieces(const compute_job *job, uint32_t call, core_str_t pattern) {
    core_str_t left = pattern;
    screendoc_piece piece;
    tree_literal(job, pattern);
    while (screendoc_piece_next(&left, &piece)) {
        if (piece.open) {
            compute_tell(job, "between ${ and } stands a path or a function, such as ${name} or ${formatNumber(value: guests)}, without a \\ before it.");
            return false;
        }
        if (piece.bound && !compute_expression(job, piece.path, call)) return false;
    }
    return true;
}

static bool tree_catalog(const compute_job *job, const compute_function *function, const json_value_t *given) {
    core_str_t name = core_str_from_cstr(function->name);
    if (function->catalog == NULL) {
        if (given == NULL) return true;
        compute_tell_named(job, (screendoc_reason){.before = "the function ", .given = name, .after = " takes no \"catalogId\"."});
        return false;
    }
    if (core_str_eq(screendoc_text(given), core_str_from_cstr(function->catalog))) return true;
    compute_tell_named(job, (screendoc_reason){.before = "the function ", .given = name, .after = " needs \"catalogId\": ", .more = function->catalog});
    return false;
}

static bool tree_put(const compute_job *job, uint32_t parent, core_str_t name, const json_value_t *given) {
    compute_node *node = compute_add(job, parent, name);
    if (node != NULL) node->json = given;
    return node != NULL;
}

static bool tree_members(const compute_job *job, uint32_t parent, const json_value_t *members) {
    for (size_t index = 0; index < json_len(members); index++) {
        if (!tree_put(job, parent, json_key_at(members, index), json_at(members, index))) return false;
    }
    return true;
}

static const compute_function *tree_function(const compute_job *job, const json_value_t *given) {
    static const char *const keys[] = {"@call", "args", "catalogId"};
    core_str_t name = screendoc_text(screendoc_get(given, "@call"));
    const compute_function *function = compute_function_named(name);
    if (!compute_only(job, given, screendoc_names_text(keys, sizeof keys / sizeof *keys))) return NULL;
    if (function == NULL) {
        screendoc_reason reason = {.before = "there is no function ", .given = name, .after = ". Possible: ", .names = compute_names_functions(job)};
        compute_tell_named(job, reason);
        return NULL;
    }
    return tree_catalog(job, function, screendoc_get(given, "catalogId")) ? function : NULL;
}

static bool tree_call(const compute_job *job, uint32_t place, const json_value_t *given) {
    const compute_function *function = tree_function(job, given);
    const json_value_t *args = screendoc_get(given, "args");
    if (function == NULL || !compute_only(job, args, compute_names_takes(job, function))) return false;
    job->work->nodes[place].kind = COMPUTE_NODE_CALL;
    job->work->nodes[place].function = function;
    if (function != compute_functions) return tree_members(job, place, args);
    core_str_t pattern = screendoc_text(screendoc_get(args, "value"));
    job->work->nodes[place].text = pattern;
    if (pattern.ptr != NULL) return tree_pieces(job, place, pattern);
    compute_tell(job, "the function formatString needs args.value as text.");
    return false;
}

static bool tree_object(const compute_job *job, uint32_t place, const json_value_t *given) {
    static const char *const keys[] = {"@path"};
    compute_node *node = &job->work->nodes[place];
    if (screendoc_get(given, "@call") != NULL) return tree_call(job, place, given);
    if (screendoc_get(given, "@path") != NULL) {
        node->kind = COMPUTE_NODE_PATH;
        node->text = screendoc_text(screendoc_get(given, "@path"));
        return compute_only(job, given, screendoc_names_text(keys, 1));
    }
    const compute_function *around = place == 0 ? NULL : job->work->nodes[node->parent].function;
    const compute_take *take = around == NULL ? NULL : compute_take_named(around, node->name);
    if (take != NULL && take->types == COMPUTE_CASES) {
        node->kind = COMPUTE_NODE_CASES;
        return tree_members(job, place, given);
    }
    compute_tell(job, "must be text, {\"@path\":\"...\"} or a function, {\"@call\":\"...\",\"args\":{...}}.");
    return false;
}

static bool tree_series(const compute_job *job, uint32_t place, const json_value_t *given) {
    job->work->nodes[place].kind = COMPUTE_NODE_SERIES;
    for (size_t index = 0; index < json_len(given); index++) {
        if (!tree_put(job, place, core_str_from_cstr(""), json_at(given, index))) return false;
    }
    return true;
}

static uint32_t tree_written(const json_value_t *given, core_str_t *text) {
    bool is_on = false;
    if (json_get_str(given, text)) return COMPUTE_NODE_TEXT;
    if (json_number_text(given, text)) return COMPUTE_NODE_NUMBER;
    return json_get_bool(given, &is_on) ? COMPUTE_NODE_SWITCH : 0;
}

static bool tree_open(const compute_job *job, uint32_t place) {
    compute_node *node = &job->work->nodes[place];
    const json_value_t *given = node->json;
    if (json_type(given) == JSON_OBJECT) return tree_object(job, place, given);
    if (json_type(given) == JSON_ARRAY && place > 0) return tree_series(job, place, given);
    node->kind = tree_written(given, &node->text);
    if (node->kind == COMPUTE_NODE_TEXT) tree_literal(job, node->text);
    if (node->kind == COMPUTE_NODE_TEXT || (node->kind != 0 && place > 0)) return true;
    compute_tell(job, "must be text, {\"@path\":\"...\"} or a function, {\"@call\":\"...\",\"args\":{...}}.");
    return false;
}

bool compute_tree(const compute_job *job, const json_value_t *given) {
    screendoc_compute *work = job->work;
    work->count = 0;
    work->broken = false;
    if (!tree_put(job, 0, core_str_from_cstr(""), given)) return false;
    for (uint32_t index = 0; index < work->count; index++) {
        if (work->nodes[index].json != NULL && !tree_open(job, index)) return false;
    }
    return true;
}
