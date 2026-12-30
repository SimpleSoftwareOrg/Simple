#include "lib/view/screendiff/src/screendiff_internal.h"

typedef enum { SHOWN_ALWAYS = 0, SHOWN_NEVER, SHOWN_UNDER, SHOWN_KINDS } shown_kind;

typedef struct shown_form {
    const char *plain;
    const char *worded;
} shown_form;

typedef shown_form shown_forms[SHOWN_KINDS][SHOWN_KINDS];

static const shown_forms shown_part = {
    [SHOWN_ALWAYS] = {[SHOWN_NEVER] = {"\"~a\" is never shown now.", "\"~a\" is never shown now."},
                      [SHOWN_UNDER] = {"\"~a\" is shown only under a condition now.", "\"~a\" is shown only when ~n now."}},
    [SHOWN_NEVER] = {[SHOWN_ALWAYS] = {"\"~a\" is no longer hidden.", "\"~a\" is no longer hidden."},
                     [SHOWN_UNDER] = {"\"~a\" is shown only under a condition now, before never.", "\"~a\" is shown only when ~n now, before never."}},
    [SHOWN_UNDER] = {[SHOWN_ALWAYS] = {"The condition of \"~a\" is gone.", "The condition of \"~a\" is gone: it was shown only when ~w."},
                     [SHOWN_NEVER] = {"\"~a\" is never shown now.", "\"~a\" is never shown now, before only when ~w."},
                     [SHOWN_UNDER] = {"\"~a\" is shown under another condition now.", "\"~a\" is shown only when ~n now, before only when ~w."}}};

static const shown_forms shown_button = {
    [SHOWN_ALWAYS] = {[SHOWN_NEVER] = {"The button \"~a\" can never be pressed now.", "The button \"~a\" can never be pressed now."},
                      [SHOWN_UNDER] = {"The button \"~a\" can be pressed only under a condition now.",
                                       "The button \"~a\" can be pressed only when ~n now."}},
    [SHOWN_NEVER] = {[SHOWN_ALWAYS] = {"The button \"~a\" could never be pressed. That is gone.", "The button \"~a\" could never be pressed. That is gone."},
                     [SHOWN_UNDER] = {"The button \"~a\" can be pressed only under a condition now, before never.",
                                      "The button \"~a\" can be pressed only when ~n now, before never."}},
    [SHOWN_UNDER] = {[SHOWN_ALWAYS] = {"The condition of the button \"~a\" is gone.",
                                       "The condition of the button \"~a\" is gone: it could be pressed only when ~w."},
                     [SHOWN_NEVER] = {"The button \"~a\" can never be pressed now.", "The button \"~a\" can never be pressed now, before only when ~w."},
                     [SHOWN_UNDER] = {"The button \"~a\" can be pressed under another condition now.",
                                      "The button \"~a\" can be pressed only when ~n now, before only when ~w."}}};

static shown_kind shown_of(const json_value_t *condition) {
    bool flag = true;
    if (json_get_bool(condition, &flag)) return flag ? SHOWN_ALWAYS : SHOWN_NEVER;
    return diff_empty(condition) ? SHOWN_ALWAYS : SHOWN_UNDER;
}

static void shown_tell(diff_work *work, const shown_forms forms, const diff_pair *condition) {
    shown_kind was = shown_of(condition->before);
    shown_kind now = shown_of(condition->after);
    if (was == now && (now != SHOWN_UNDER || diff_same(work, condition))) return;
    const diff_said said = {.now = diff_when(work, condition->after), .was = diff_when(work, condition->before)};
    bool worded = (now != SHOWN_UNDER || said.now.len > 0) && (was != SHOWN_UNDER || said.was.len > 0);
    const shown_form *form = &forms[was][now];
    diff_say(work, worded ? form->worded : form->plain, &said);
}

static bool shown_others(const diff_work *work) {
    const diff_tree *before = &work->rooms->before;
    const diff_tree *after = &work->rooms->after;
    if (before->count != after->count) return true;
    for (uint32_t index = 0; index < after->count; index++) {
        if (!core_str_eq(before->names[index], after->names[index])) return true;
    }
    return false;
}

static const json_value_t *shown_check(const json_value_t *checks) {
    return json_len(checks) == 1 ? diff_get(json_at(checks, 0), "condition") : checks;
}

static void shown_checks(diff_work *work, const diff_pair *part) {
    const diff_pair checks = diff_member(part, "@checks");
    const diff_pair condition = {.before = shown_check(checks.before), .after = shown_check(checks.after)};
    const diff_pair first = {.before = json_at(checks.before, 0), .after = json_at(checks.after, 0)};
    const diff_pair message = diff_member(&first, "message");
    uint32_t before = work->found->count;
    if (diff_same(work, &checks)) return;
    shown_tell(work, shown_button, &condition);
    if (first.before != NULL && first.after != NULL && !diff_same(work, &message)) {
        diff_say(work, "Where the button \"~a\" cannot be pressed it says \"~n\", before \"~w\".",
                 &(diff_said){.now = diff_string(message.after), .was = diff_string(message.before)});
    }
    if (work->found->count == before) diff_say(work, "When the button \"~a\" can be pressed changed.", &(diff_said){0});
}

void diff_conditions(diff_work *work, const diff_pair *part) {
    const diff_pair shown = diff_member(part, "juiShown");
    uint32_t before = work->found->count;
    shown_checks(work, part);
    shown_tell(work, shown_part, &shown);
    if (work->found->count > before || shown_of(shown.before) != SHOWN_UNDER || shown_of(shown.after) != SHOWN_UNDER) return;
    if (shown_others(work)) diff_say(work, "What stands under the condition of \"~a\" changed.", &(diff_said){0});
}
