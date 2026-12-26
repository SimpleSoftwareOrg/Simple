#include "apps/factory/loop/issue/loopgithub.h"

#include <stddef.h>
#include <string.h>

#include "apps/factory/loop/issue/src/loopgithub_get.h"
#include "apps/factory/loop/read/looptext.h"

const json_value_t *loopgithub_get(const json_value_t *root, const char *name) {
    return json_obj_get(root, core_str_from_cstr(name));
}

bool loopgithub_text(const json_value_t *root, const char *name, core_str_t *text) {
    return json_get_str(loopgithub_get(root, name), text);
}

const json_value_t *loopgithub_root(core_arena_t *arena, core_str_t text) {
    const json_value_t *root = NULL;
    return json_parse(arena, text, NULL, &root, NULL) == JSON_OK ? root : NULL;
}

static bool loopgithub_body(const json_value_t *root, core_str_t *body) {
    const json_value_t *value = loopgithub_get(root, "body");
    return json_type(value) == JSON_NULL || json_get_str(value, body);
}

static bool loopgithub_labels(const json_value_t *list, loopissue *issue) {
    if (json_type(list) != JSON_ARRAY || json_len(list) > LOOPISSUE_LABELS) return false;
    for (size_t index = 0; index < json_len(list); index++) {
        if (!loopgithub_text(json_at(list, index), "name", &issue->label[index])) return false;
        issue->labels++;
    }
    return true;
}

static bool loopgithub_comment(const json_value_t *one, loopissue *issue) {
    core_str_t author = {NULL, 0};
    core_str_t body = {NULL, 0};
    if (json_type(one) != JSON_OBJECT || !loopgithub_body(one, &body)) return false;
    (void)loopgithub_text(loopgithub_get(one, "author"), "login", &author);
    if (!core_str_eq(author, issue->author)) return true;
    if (issue->owns == LOOPISSUE_COMMENTS) return false;
    issue->own[issue->owns] = body;
    issue->owns++;
    return true;
}

static bool loopgithub_comments(const json_value_t *list, loopissue *issue) {
    if (list == NULL || json_type(list) == JSON_NULL) return true;
    if (json_type(list) != JSON_ARRAY) return false;
    for (size_t index = 0; index < json_len(list); index++) {
        if (!loopgithub_comment(json_at(list, index), issue)) return false;
    }
    return true;
}

bool loopgithub_read_issue(core_arena_t *arena, core_str_t text, loopissue *issue) {
    const json_value_t *root = loopgithub_root(arena, text);
    memset(issue, 0, sizeof *issue);
    return json_get_i64(loopgithub_get(root, "number"), &issue->number) && issue->number > 0
           && loopgithub_text(root, "state", &issue->state)
           && loopgithub_text(loopgithub_get(root, "author"), "login", &issue->author)
           && loopgithub_text(root, "title", &issue->title) && loopgithub_body(root, &issue->body)
           && loopgithub_labels(loopgithub_get(root, "labels"), issue)
           && loopgithub_comments(loopgithub_get(root, "comments"), issue);
}

bool loopgithub_read_state(core_arena_t *arena, core_str_t text, core_str_t *state) {
    return loopgithub_text(loopgithub_root(arena, text), "state", state);
}

bool loopgithub_read_deploy(core_arena_t *arena, core_str_t text, core_str_t *conclusion) {
    const json_value_t *root = loopgithub_root(arena, text);
    *conclusion = (core_str_t){NULL, 0};
    if (json_type(root) != JSON_ARRAY) return false;
    return json_len(root) == 0 || loopgithub_text(json_at(root, 0), "conclusion", conclusion);
}

static bool loopgithub_files(const json_value_t *list, loopissue_pulls *pulls, loopissue_pull *pull) {
    pull->file = &pulls->file[pulls->files];
    if (list == NULL || json_type(list) == JSON_NULL) return true;
    if (json_type(list) != JSON_ARRAY || json_len(list) > LOOPISSUE_FILES - pulls->files) return false;
    for (size_t index = 0; index < json_len(list); index++) {
        if (!loopgithub_text(json_at(list, index), "path", &pulls->file[pulls->files])) return false;
        pulls->files++;
        pull->files++;
    }
    return true;
}

bool loopgithub_read_pulls(core_arena_t *arena, core_str_t text, loopissue_pulls *pulls) {
    const json_value_t *root = loopgithub_root(arena, text);
    pulls->count = 0;
    pulls->files = 0;
    if (json_type(root) != JSON_ARRAY || json_len(root) > LOOPISSUE_PULLS) return false;
    for (size_t index = 0; index < json_len(root); index++) {
        const json_value_t *one = json_at(root, index);
        loopissue_pull *pull = &pulls->pull[index];
        *pull = (loopissue_pull){0};
        if (!json_get_i64(loopgithub_get(one, "number"), &pull->number) || pull->number <= 0) return false;
        if (!json_get_bool(loopgithub_get(one, "isDraft"), &pull->draft) || !loopgithub_body(one, &pull->body)) return false;
        if (!loopgithub_files(loopgithub_get(one, "files"), pulls, pull)) return false;
        pulls->count++;
    }
    return true;
}
