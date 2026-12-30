#include "apps/factory/loop/read/looprules.h"

#include <stddef.h>

#include "apps/factory/loop/read/looptext.h"

enum { LOOPRULES_MINUTE = 60, LOOPRULES_HOUR = 3600, LOOPRULES_PRESSES = 3, LOOPRULES_MACHINES = 6 };

enum {
    LOOPRULES_LOGIN_MINUTES = 15,
    LOOPRULES_NETWORK_MINUTES = 5,
    LOOPRULES_MACHINE_MINUTES = 10,
    LOOPRULES_LOGIN_WAIT = LOOPRULES_LOGIN_MINUTES * LOOPRULES_MINUTE,
    LOOPRULES_NETWORK_WAIT = LOOPRULES_NETWORK_MINUTES * LOOPRULES_MINUTE,
    LOOPRULES_MACHINE_WAIT = LOOPRULES_MACHINE_MINUTES * LOOPRULES_MINUTE
};

const char looprules_only_starts[] = "starts:";
const char looprules_ends_runs[] = "runs";

typedef struct looprules_row {
    const char *name;
    looprules_next next;
    uint32_t most;
    bool together;
} looprules_row;

typedef struct looprules_word {
    const char *word;
    looprules_kind kind;
} looprules_word;

typedef struct looprules_words {
    const looprules_word *word;
    size_t count;
} looprules_words;

static const looprules_row looprules_table[LOOPRULES_KINDS] = {
    [LOOPRULES_GOOD] = {"good", {LOOPRULES_READ, false, 0}, 0, false},
    [LOOPRULES_LIMIT] = {"limit", {LOOPRULES_AGAIN, false, LOOPRULES_HOUR}, 40, false},
    [LOOPRULES_LOGIN] = {"login", {LOOPRULES_AGAIN, false, LOOPRULES_LOGIN_WAIT}, 3, false},
    [LOOPRULES_NETWORK] = {"network", {LOOPRULES_AGAIN, false, LOOPRULES_NETWORK_WAIT}, 5, false},
    [LOOPRULES_MACHINE] = {"machine", {LOOPRULES_AGAIN, false, LOOPRULES_MACHINE_WAIT}, LOOPRULES_MACHINES - 1, false},
    [LOOPRULES_LOST] = {"lost", {LOOPRULES_AGAIN, false, 0}, 3, false},
    [LOOPRULES_SILENT] = {"silent", {LOOPRULES_AGAIN, false, 0}, 1, false},
    [LOOPRULES_FAILED] = {"failed", {LOOPRULES_AGAIN, true, 0}, 1, true},
    [LOOPRULES_EMPTY] = {"empty", {LOOPRULES_AGAIN, true, 0}, 1, true},
    [LOOPRULES_REFUSED] = {"refused", {LOOPRULES_AGAIN, true, 0}, 1, true},
    [LOOPRULES_CONFLICT] = {"conflict", {LOOPRULES_AGAIN, false, 0}, 2, false},
    [LOOPRULES_STEPS] = {"steps", {LOOPRULES_ON, false, 0}, 1, false},
    [LOOPRULES_SECRET] = {"secret", {LOOPRULES_ASIDE, true, 0}, 0, false},
    [LOOPRULES_UNFIT] = {"unfit", {LOOPRULES_ASIDE, false, 0}, 0, false},
    [LOOPRULES_PERSON] = {"person", {LOOPRULES_ASIDE, false, 0}, 0, false},
    [LOOPRULES_UNKNOWN] = {"unknown", {LOOPRULES_ASIDE, true, 0}, 0, false},
};

static const looprules_word looprules_steps[] = {
    {"a key or a login token is in the patch", LOOPRULES_SECRET},
    {"no Done-when list", LOOPRULES_UNFIT},
    {"cannot be used", LOOPRULES_UNFIT},
    {"outside the repository", LOOPRULES_UNFIT},
    {"belongs to a pull request", LOOPRULES_UNFIT},
    {"rules cannot be read", LOOPRULES_UNFIT},
    {"a key or a login token is in the note or in the issue", LOOPRULES_UNFIT},
    {"stopped by order", LOOPRULES_PERSON},
    {"start the issue again", LOOPRULES_REFUSED},
    {"does not match", LOOPRULES_REFUSED},
};

static const char *const looprules_outside[] = {
    "no free place", "a step failed", "a step was ended", "unexpected output", "could not be checked", "cut short",
    "lost from the store", "cannot be stored", "could not be removed", "already taken",
};

static const looprules_word looprules_causes[] = {
    {"sign-in failed", LOOPRULES_LOGIN},
    {"limit reached", LOOPRULES_LIMIT},
    {"provider error", LOOPRULES_NETWORK},
    {"lost", LOOPRULES_LOST},
    {"the agent went silent", LOOPRULES_SILENT},
    {"no answer from the service, the login is not to blame", LOOPRULES_NETWORK},
    {"refused", LOOPRULES_NETWORK},
    {"stopped by order", LOOPRULES_PERSON},
    {"no output", LOOPRULES_NETWORK},
};

static const looprules_word looprules_states[] = {
    {"crashed: the factory was restarted", LOOPRULES_LOST},
    {"the model's limit is reached", LOOPRULES_LIMIT},
    {"the agent did not start", LOOPRULES_NETWORK},
    {"ended without changes", LOOPRULES_EMPTY},
    {"ended with a refused patch", LOOPRULES_REFUSED},
    {"stopped", LOOPRULES_PERSON},
    {"timed out", LOOPRULES_FAILED},
    {"crashed", LOOPRULES_FAILED},
    {"agent failed", LOOPRULES_FAILED},
};

static const looprules_word looprules_unfinished[] = {
    {"was cut off", LOOPRULES_LOST},
    {"was stopped", LOOPRULES_PERSON},
    {"limit is reached", LOOPRULES_LIMIT},
    {"did not start", LOOPRULES_NETWORK},
    {"ran out of time", LOOPRULES_FAILED},
    {"crashed", LOOPRULES_FAILED},
    {"the agent failed", LOOPRULES_FAILED},
};

static const looprules_words looprules_of_steps = {looprules_steps, sizeof looprules_steps / sizeof looprules_steps[0]};
static const looprules_words looprules_of_states = {looprules_states, sizeof looprules_states / sizeof looprules_states[0]};
static const looprules_words looprules_of_unfinished = {looprules_unfinished,
                                                        sizeof looprules_unfinished / sizeof looprules_unfinished[0]};

const char *looprules_name(looprules_kind kind) {
    return kind < LOOPRULES_KINDS ? looprules_table[kind].name : "unknown";
}

looprules_kind looprules_kind_of(core_str_t name) {
    looprules_kind kind = LOOPRULES_GOOD;
    while (kind < LOOPRULES_KINDS && !looptext_is(name, looprules_table[kind].name)) kind++;
    return kind < LOOPRULES_KINDS ? kind : LOOPRULES_UNKNOWN;
}

bool looprules_together(looprules_kind kind) {
    return kind < LOOPRULES_KINDS && looprules_table[kind].together;
}

static looprules_kind looprules_first(const looprules_words *words, core_str_t text, looprules_kind other) {
    for (size_t index = 0; index < words->count; index++) {
        if (looptext_has(text, words->word[index].word)) return words->word[index].kind;
    }
    return other;
}

static bool looprules_is_outside(core_str_t state) {
    return looptext_has_any(state, looprules_outside, sizeof looprules_outside / sizeof looprules_outside[0]);
}

static looprules_kind looprules_cause(core_str_t cause, looprules_kind other) {
    for (size_t index = 0; index < sizeof looprules_causes / sizeof looprules_causes[0]; index++) {
        if (looptext_is(cause, looprules_causes[index].word)) return looprules_causes[index].kind;
    }
    return other;
}

static core_str_t looprules_first_word(core_str_t state) {
    size_t length = 0;
    while (length < state.len && state.ptr[length] != ' ' && state.ptr[length] != ',') length++;
    return looptext_head(state, length);
}

static looprules_kind looprules_of_failed(core_str_t state) {
    return looprules_first(&looprules_of_steps, state, looprules_is_outside(state) ? LOOPRULES_NETWORK : LOOPRULES_UNKNOWN);
}

static looprules_kind looprules_discarded(const loopread_view *view) {
    if (view->outcome.len == 0 || looptext_is(view->outcome, "success")) return LOOPRULES_PERSON;
    return looprules_cause(view->cause, LOOPRULES_FAILED);
}

static bool looprules_out_of_steps(const loopread_view *view) {
    return view->hash.len > 0 && looptext_begins(view->cause, "the limit of ") && looptext_has(view->cause, " steps was reached");
}

static looprules_kind looprules_ended(const loopread_view *view, core_str_t word) {
    if (view->not_ready && !looptext_is(word, "discarded")) return LOOPRULES_MACHINE;
    if (looptext_is(word, "ready") && looprules_out_of_steps(view)) return LOOPRULES_STEPS;
    if (view->unfinished.len > 0) {
        return looprules_cause(view->cause, looprules_first(&looprules_of_unfinished, view->unfinished, LOOPRULES_UNKNOWN));
    }
    if (looptext_is(word, "ready")) {
        return looptext_is(view->outcome, "success") && view->hash.len > 0 ? LOOPRULES_GOOD : LOOPRULES_UNKNOWN;
    }
    if (looptext_is(word, "discarded")) return looprules_discarded(view);
    return looprules_cause(view->cause, looprules_first(&looprules_of_states, view->state, LOOPRULES_UNKNOWN));
}

looprules_kind looprules_ending(const loopread_view *view) {
    const core_str_t word = looprules_first_word(view->state);
    if (loopread_working(word)) return LOOPRULES_WORKS;
    if (looptext_is(word, "published") || looptext_has(view->state, "after the merge")) return LOOPRULES_PUBLISHED;
    if (looptext_has(view->state, "failed at publish")) return LOOPRULES_PUBLISH;
    if (looptext_is(word, "failed") || looptext_has(view->state, "failed at ")) return looprules_of_failed(view->state);
    return looprules_ended(view, word);
}

static const int64_t LOOPRULES_BACKOFF_FACTOR = 2;

looprules_next looprules_rule(looprules_kind kind, uint32_t before) {
    const looprules_row *row = &looprules_table[kind < LOOPRULES_KINDS ? kind : LOOPRULES_UNKNOWN];
    looprules_next next = row->next;
    if (next.then != LOOPRULES_AGAIN && next.then != LOOPRULES_ON) return next;
    if (before >= row->most) {
        next.then = kind == LOOPRULES_LOGIN ? LOOPRULES_STOP : LOOPRULES_ASIDE;
        next.bad = kind != LOOPRULES_LOGIN && kind != LOOPRULES_CONFLICT && kind != LOOPRULES_MACHINE;
        next.wait = 0;
        return next;
    }
    for (uint32_t turn = 0; kind == LOOPRULES_NETWORK && turn < before; turn++) next.wait *= LOOPRULES_BACKOFF_FACTOR;
    return next;
}

bool looprules_publish_again(core_str_t state, uint32_t before) {
    return before < LOOPRULES_PRESSES && (looptext_has(state, "publish again") || looprules_is_outside(state));
}
