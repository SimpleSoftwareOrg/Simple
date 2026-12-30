#include "lib/view/screendiff/src/screendiff_internal.h"

typedef struct shown_form {
    const char *plain;
    const char *worded;
} shown_form;

typedef struct shown_forms {
    shown_form ways[DIFF_SHOWN_KINDS][DIFF_SHOWN_KINDS];
} shown_forms;

static const shown_forms shown_part = {.ways = {
    [DIFF_ALWAYS] = {[DIFF_NEVER] = {"~p is never shown now.", "~p is never shown now."},
                      [DIFF_UNDER] = {"~p is shown only under a condition now.", "~p is shown only when ~n now."}},
    [DIFF_NEVER] = {[DIFF_ALWAYS] = {"~p is no longer hidden.", "~p is no longer hidden."},
                     [DIFF_UNDER] = {"~p is shown only under a condition now, before never.", "~p is shown only when ~n now, before never."}},
    [DIFF_UNDER] = {[DIFF_ALWAYS] = {"The condition of ~p is gone.", "The condition of ~p is gone: it was shown only when ~w."},
                     [DIFF_NEVER] = {"~p is never shown now.", "~p is never shown now, before only when ~w."},
                     [DIFF_UNDER] = {"~p is shown under another condition now.", "~p is shown only when ~n now, before only when ~w."}}}};

static const shown_forms shown_button = {.ways = {
    [DIFF_ALWAYS] = {[DIFF_NEVER] = {"~b can never be pressed now.", "~b can never be pressed now."},
                      [DIFF_UNDER] = {"~b can be pressed only under a condition now.",
                                       "~b can be pressed only when ~n now."}},
    [DIFF_NEVER] = {[DIFF_ALWAYS] = {"~b could never be pressed. That is gone.", "~b could never be pressed. That is gone."},
                     [DIFF_UNDER] = {"~b can be pressed only under a condition now, before never.",
                                      "~b can be pressed only when ~n now, before never."}},
    [DIFF_UNDER] = {[DIFF_ALWAYS] = {"The condition of ~b is gone.",
                                       "The condition of ~b is gone: it could be pressed only when ~w."},
                     [DIFF_NEVER] = {"~b can never be pressed now.", "~b can never be pressed now, before only when ~w."},
                     [DIFF_UNDER] = {"~b can be pressed under another condition now.",
                                      "~b can be pressed only when ~n now, before only when ~w."}}}};

diff_shown diff_shown_of(const json_value_t *condition) {
    bool flag = true;
    if (json_get_bool(condition, &flag)) return flag ? DIFF_ALWAYS : DIFF_NEVER;
    return diff_empty(condition) ? DIFF_ALWAYS : DIFF_UNDER;
}

static void shown_tell(diff_work *work, const shown_forms *forms, const diff_pair *condition) {
    diff_shown was = diff_shown_of(condition->before);
    diff_shown now = diff_shown_of(condition->after);
    if (was == now && (now != DIFF_UNDER || diff_same(work, condition))) return;
    const diff_said said = {.now = diff_when(work, condition->after), .was = diff_when(work, condition->before)};
    bool worded = (now != DIFF_UNDER || said.now.len > 0) && (was != DIFF_UNDER || said.was.len > 0);
    const shown_form *form = &forms->ways[was][now];
    diff_say(work, worded ? form->worded : form->plain, &said);
}

bool diff_others(const diff_work *work) {
    const diff_tree *before = &work->rooms->before;
    const diff_tree *after = &work->rooms->after;
    if (before->count != after->count) return true;
    for (uint32_t index = 0; index < after->count; index++) {
        if (!core_str_eq(before->names[index], after->names[index])) return true;
    }
    return false;
}

const json_value_t *diff_check(const json_value_t *checks) {
    return json_len(checks) == 1 ? diff_get(json_at(checks, 0), "condition") : checks;
}

static void shown_checks(diff_work *work, const diff_pair *part) {
    const diff_pair checks = diff_member(part, "@checks");
    const diff_pair condition = {.before = diff_check(checks.before), .after = diff_check(checks.after)};
    const diff_pair first = {.before = json_at(checks.before, 0), .after = json_at(checks.after, 0)};
    const diff_pair message = diff_member(&first, "message");
    uint32_t before = work->found->count;
    if (diff_same(work, &checks)) return;
    shown_tell(work, &shown_button, &condition);
    if (first.before != NULL && first.after != NULL && !diff_same(work, &message)) {
        diff_say(work, "Where ~b cannot be pressed it says \"~n\", before \"~w\".",
                 &(diff_said){.now = diff_string(message.after), .was = diff_string(message.before)});
    }
    if (work->found->count == before) diff_say(work, "When ~b can be pressed changed.", &(diff_said){0});
}

void diff_conditions(diff_work *work, const diff_pair *part) {
    const diff_pair shown = diff_member(part, "juiShown");
    uint32_t before = work->found->count;
    shown_checks(work, part);
    shown_tell(work, &shown_part, &shown);
    if (work->found->count > before || diff_shown_of(shown.before) == DIFF_ALWAYS || diff_shown_of(shown.after) == DIFF_ALWAYS) return;
    if (diff_others(work)) diff_say_once(work, "What stands under the condition of ~p changed.", &(diff_said){0});
}
