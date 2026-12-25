#include <string.h>

#include "lib/ds/shread/src/shread_internal.h"

typedef enum find_kind { FIND_UNKNOWN = 0, FIND_OR, FIND_NOT, FIND_PRINT, FIND_DEEPEST, FIND_TYPE, FIND_NAME, FIND_SAME_NAME, FIND_PATH } find_kind;

typedef struct find_term {
    const char *name;
    find_kind kind;
} find_term;

static const find_term g_terms[] = {
    {"-o", FIND_OR},       {"-not", FIND_NOT},  {"!", FIND_NOT},           {"-print", FIND_PRINT}, {"-maxdepth", FIND_DEEPEST},
    {"-type", FIND_TYPE},  {"-name", FIND_NAME}, {"-iname", FIND_SAME_NAME}, {"-path", FIND_PATH},
};

static find_kind kind_of(core_str_t word) {
    for (size_t index = 0; index < sizeof g_terms / sizeof g_terms[0]; index++) {
        if (shread_is(word, g_terms[index].name)) return g_terms[index].kind;
    }
    return FIND_UNKNOWN;
}

static bool begins_terms(core_str_t word) {
    return shread_begins(word, '-') || shread_begins(word, '!') || shread_begins(word, '(') || shread_begins(word, ')') || shread_begins(word, ',');
}

static bool value_ok(shread_run *run, find_kind kind, core_str_t value) {
    uint64_t deepest = 0;
    if (kind == FIND_TYPE) return shread_is(value, "f") || shread_is(value, "d") || shread_is(value, "l");
    if (kind == FIND_PATH && value.len != 0 && value.ptr[value.len - 1u] == '/') return false;
    if (kind != FIND_DEEPEST) return shread_pattern_ok(value);
    if (!shread_number(value, &deepest)) return false;
    run->find.deepest = (size_t)deepest;
    return true;
}

static bool term_ok(shread_run *run, size_t *index, bool *wanted) {
    const shread_call *call = &run->call;
    find_kind kind = kind_of(call->words[*index]);
    if (kind == FIND_UNKNOWN || (kind == FIND_OR && (*wanted || *index == run->find.terms))) return false;
    *wanted = kind == FIND_OR || kind == FIND_NOT;
    if (kind == FIND_PRINT) run->find.prints_itself = true;
    if (kind < FIND_DEEPEST) return true;
    (*index)++;
    return *index < call->count && value_ok(run, kind, call->words[*index]);
}

static bool has_moving_print(const shread_call *call, size_t terms) {
    bool printed = false;
    bool behind = false;
    bool several = false;
    for (size_t index = terms; index < call->count; index++) {
        find_kind kind = kind_of(call->words[index]);
        several = several || kind == FIND_OR;
        behind = behind || (printed && kind > FIND_PRINT);
        printed = kind == FIND_PRINT || (printed && kind != FIND_OR);
        if (kind >= FIND_DEEPEST) index++;
    }
    return several && behind;
}

static bool terms_ok(shread_run *run) {
    bool wanted = false;
    for (size_t index = run->find.terms; index < run->call.count; index++) {
        if (!term_ok(run, &index, &wanted)) return false;
    }
    return !wanted && !has_moving_print(&run->call, run->find.terms);
}

bool shread_find_ready(shread_run *run) {
    shread_find *find = &run->find;
    find->terms = 1;
    find->next = 1;
    find->deepest = SIZE_MAX;
    while (find->terms < run->call.count && !begins_terms(run->call.words[find->terms])) find->terms++;
    return terms_ok(run);
}

static bool has_type(const treerows_row *row, char type) {
    bool link = !shread_is_folder(row) && row->mode == TREEROWS_LINK;
    if (type == 'd') return shread_is_folder(row);
    return !shread_is_folder(row) && link == (type == 'l');
}

static bool holds(shread_run *run, find_kind kind, core_str_t value) {
    core_str_t shown = shread_shown(run);
    if (kind == FIND_PRINT) run->find.prints++;
    if (kind == FIND_TYPE) return has_type(run->walk.spot.row, value.ptr[0]);
    if (kind == FIND_PATH) return shread_match(value, shown, false);
    if (kind == FIND_NAME || kind == FIND_SAME_NAME) return shread_match(value, shread_base(shown), kind == FIND_SAME_NAME);
    return true;
}

static bool judge_terms(shread_run *run) {
    const shread_call *call = &run->call;
    bool result = true;
    bool wanted = true;
    for (size_t index = run->find.terms; index < call->count; index++) {
        find_kind kind = kind_of(call->words[index]);
        if (kind == FIND_OR) {
            if (result) return true;
            result = true;
        } else if (kind == FIND_NOT) {
            wanted = !wanted;
        } else {
            if (kind >= FIND_DEEPEST) index++;
            if (result) result = holds(run, kind, call->words[index]) == wanted;
            wanted = true;
        }
    }
    return result;
}

static void judge(shread_run *run) {
    if (judge_terms(run) && !run->find.prints_itself) run->find.prints = 1;
    shread_spend(run, (run->call.count - run->find.terms) * SHREAD_STEP);
    run->find.judged = true;
}

static void start(shread_run *run) {
    shread_find *find = &run->find;
    bool bare = find->terms == 1 && find->next == 1;
    if (!bare && find->next >= find->terms) {
        run->finished = true;
        return;
    }
    run->name = bare ? core_str_from_cstr(".") : run->call.words[find->next];
    find->next++;
    shread_found found = shread_resolve(run, run->name, false, &run->spot);
    if (found != SHREAD_FOUND) {
        shread_say(run, ": '", "': ", found);
        return;
    }
    shread_walk_begin(run);
    find->walking = true;
    find->judged = false;
}

static void onward(shread_run *run) {
    const treerows_row *row = run->walk.spot.row;
    bool enter = shread_is_folder(row) && run->walk.depth < run->find.deepest;
    if (enter && row != NULL) {
        run->not_ours = true;
        return;
    }
    run->find.walking = shread_walk_next(run, enter);
    run->find.judged = false;
}

void shread_find_step(shread_run *run) {
    shread_find *find = &run->find;
    if (!find->walking) {
        start(run);
    } else if (!find->judged) {
        judge(run);
    } else if (find->prints != 0) {
        shread_put(run, shread_shown(run));
        shread_put_word(run, "\n");
        find->prints--;
    } else {
        onward(run);
    }
}
