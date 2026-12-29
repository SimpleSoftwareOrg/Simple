#include "apps/club/face/tests/say_kit_internal.h"

enum { SAY_CALLS = 32 };

typedef struct say_work {
    const json_value_t *wanted;
    const say_row *scene;
    say_value value;
    size_t open;
    say_call calls[SAY_CALLS];
} say_work;

static say_work say_working;

say_value say_plain(const json_value_t *given) {
    say_value value = {0};
    json_type_t type = json_type(given);
    if (type == JSON_STRING && json_get_str(given, &value.text)) value.sort = SAY_TEXT;
    else if (type == JSON_BOOL && json_get_bool(given, &value.holds)) value.sort = SAY_SWITCH;
    else if (type == JSON_NUMBER && json_get_i64(given, &value.number)) value.sort = SAY_NUMBER;
    else if (type == JSON_ARRAY) value = (say_value){.sort = SAY_LIST, .list = given};
    else if (type != JSON_NULL) return say_broken("a value of an unknown sort");
    return value;
}

static const json_value_t *say_cell(const say_row *scene, const json_value_t *row, core_str_t key) {
    core_str_t like = {0};
    const json_value_t *cell = json_obj_get(row, key);
    if (cell != NULL || !json_get_str(say_get(row, "like"), &like)) return cell;
    return json_obj_get(json_obj_get(say_get(scene->root, "likes"), like), key);
}

say_value say_look(const say_row *scene, core_str_t path) {
    bool whole = core_str_starts_with(path, core_str_from_cstr("/"));
    const json_value_t *found = whole ? scene->root : scene->row;
    core_str_t rest = whole ? (core_str_t){path.ptr + 1, path.len - 1u} : path;
    while (rest.len > 0) {
        core_str_t key = rest;
        core_str_t after = {0};
        if (!core_str_split_once(rest, core_str_from_cstr("/"), &key, &after)) key = rest;
        found = say_cell(scene, found, key);
        rest = after;
    }
    return found == NULL ? say_broken("a fact that is not in the data") : say_plain(found);
}

static void say_gather(say_call *call, say_value value) {
    if (call->function->gathers == SAY_GATHERS_SWITCHES) {
        if (value.sort == SAY_SWITCH && value.holds) call->holding++;
        return;
    }
    if (value.sort != SAY_TEXT && value.sort != SAY_NONE) say_wrong("a pattern with something that is no text");
    core_buf_put_str(&call->said, value.text);
}

static void say_deliver(say_work *work, say_value value) {
    if (work->open == 0) {
        work->value = value;
        return;
    }
    say_call *call = &work->calls[work->open - 1u];
    if (call->step < SAY_TAKES) call->got[call->step] = value;
    else say_gather(call, value);
    call->step++;
}

static const json_value_t *say_list_of(const say_function *function, const json_value_t *takes) {
    core_str_t pattern = {0};
    if (function->gathers == SAY_GATHERS_NOTHING) return NULL;
    if (function->gathers == SAY_GATHERS_SWITCHES) return say_get(takes, "values");
    if (!json_get_str(say_get(takes, "value"), &pattern)) say_wrong("a pattern that is no text");
    return say_pieces(pattern);
}

static void say_open(say_work *work, const say_function *function, const json_value_t *takes) {
    if (work->open >= SAY_CALLS) {
        say_deliver(work, say_broken("calls that go too deep"));
        return;
    }
    say_call *call = &work->calls[work->open];
    *call = (say_call){.function = function, .takes = takes, .scene = work->scene, .list = say_list_of(function, takes)};
    if (function->gathers == SAY_GATHERS_TEXTS) call->said = say_place();
    work->open++;
}

static void say_begin(say_work *work, const json_value_t *given) {
    core_str_t name = {0};
    if (json_type(given) != JSON_OBJECT) {
        say_deliver(work, say_plain(given));
        return;
    }
    if (json_get_str(say_get(given, "@path"), &name)) {
        say_deliver(work, say_look(work->scene, name));
        return;
    }
    const say_function *function = json_get_str(say_get(given, "@call"), &name) ? say_function_named(name) : NULL;
    if (function != NULL) say_open(work, function, say_get(given, "args"));
    else say_deliver(work, say_broken("an object that is no call, or a function this kit does not know"));
}

static const json_value_t *say_next(say_call *call) {
    for (; call->step < SAY_TAKES; call->step++) {
        const char *name = call->function->takes[call->step];
        const json_value_t *given = name == NULL ? NULL : say_get(call->takes, name);
        if (given != NULL) return given;
    }
    return json_at(call->list, call->step - SAY_TAKES);
}

static void say_go_on(say_work *work) {
    say_call *call = &work->calls[work->open - 1u];
    work->wanted = say_next(call);
    if (work->wanted != NULL) return;
    say_value value = call->function->rule(call);
    work->open--;
    if (value.sort == SAY_LATER) work->wanted = value.list;
    else say_deliver(work, value);
}

say_value say_compute(const json_value_t *given, const say_row *scene) {
    say_work *work = &say_working;
    work->scene = scene;
    work->open = 0;
    work->wanted = NULL;
    say_begin(work, given);
    while (work->open > 0 || work->wanted != NULL) {
        const json_value_t *wanted = work->wanted;
        work->wanted = NULL;
        if (wanted != NULL) say_begin(work, wanted);
        else say_go_on(work);
    }
    return work->value;
}
