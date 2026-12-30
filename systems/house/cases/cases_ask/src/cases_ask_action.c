#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { ACTION_KEYS = 5, DONE_KEYS = 4 };

static const char *const action_keys[ACTION_KEYS] = {"case", "number", "what", "due", "assignee"};
static const char *const done_keys[DONE_KEYS] = {"case", "number", "result", "done"};
static const cases_words_text_rule what_rule = {
    .name = "what", .missing = "what is required for a new action",
    .wrong = "what must be 1 to 500 bytes of text; new line and tab are its only control characters", .least = 1,
    .most = CASES_WHAT_MAX, .long_text = true};
static const cases_words_text_rule result_rule = {
    .name = "result", .wrong = "result must be at most 2000 bytes of text; new line and tab are its only control characters",
    .most = CASES_RESULT_MAX, .long_text = true};

typedef struct action_draft {
    cases_action_set event;
    const cases_file_action *found;
    core_str_t what;
} action_draft;

static void find_action(const cases_ask_run *run, uint32_t case_id, uint32_t action, const cases_file_action **found) {
    if (args_failing(run->reader)) return;
    *found = cases_file_action_of(run->facts.actions, case_id, action);
    if (*found != NULL) return;
    cases_ask_outcome(run, CASES_SEEN_INVALID);
    cases_ask_fail_number(run->reader, "Not found: this case has no action ", action, "; nothing was changed.");
}

static void read_assignee(const cases_ask_run *run, action_draft *draft) {
    uint32_t assignee = cases_words_id(run->reader, "assignee", false);
    if (assignee == 0u) return;
    if (!house_roles_active(run->facts.roles, assignee)) {
        cases_ask_fail_number(run->reader, "assignee ", assignee, " is not an active directory person");
        return;
    }
    draft->event.assignee = assignee;
}

static void name_action(const cases_ask_run *run, action_draft *draft) {
    const cases_actions *actions = run->facts.actions;
    cases_words_text_rule rule = what_rule;
    if (draft->event.action != 0u) find_action(run, draft->event.case_id, draft->event.action, &draft->found);
    if (draft->found != NULL) rule.missing = NULL;
    draft->what = cases_words_text(run->reader, &rule);
    if (args_failing(run->reader) || draft->found != NULL) return;
    if (cases_file_bounded(actions->action_count, CASES_FILE_ACTIONS) >= CASES_FILE_ACTIONS) {
        cases_ask_limit(run, "Refused: the case files hold 512 actions, the most they can; nothing was changed.");
        return;
    }
    draft->event.action = cases_file_next_action(actions, draft->event.case_id);
    if (draft->event.action == 0u) cases_ask_limit(run, "Refused: this case has used every action number; nothing was changed.");
}

static void keep_old(const cases_ask_run *run, action_draft *draft, bool due_given, bool assignee_given) {
    const cases_file_action *found = draft->found;
    if (found == NULL || args_failing(run->reader)) return;
    if (draft->what.ptr == NULL) draft->what = cases_file_action_what(run->facts.actions, found);
    if (!due_given) draft->event.due = found->due;
    if (!assignee_given) draft->event.assignee = found->assignee;
}

static void what_room(const cases_ask_run *run, action_draft *draft) {
    const cases_file_action *found = draft->found;
    uint32_t room = cases_file_action_room(run->facts.actions, found == NULL ? 0u : found->what_start,
                                           found == NULL ? 0u : found->what_bytes);
    draft->event.what_bytes = core_at_most_u16(draft->what.len, CASES_WHAT_MAX);
    if (args_failing(run->reader) || room >= draft->what.len) return;
    cases_ask_limit(run, "Refused: the action texts are full; nothing was changed.");
}

void cases_ask_action(const cases_ask_run *run) {
    action_draft draft = {.event = {.editor = run->caller.person}};
    house_case_ask ask = {.action = HOUSE_CASE_ADD_ACTION};
    cases_ask_record record = {.kind = CASES_ACTION_SET, .fixed = &draft.event};
    cases_ask_note note = {.head = "Saved action ", .middle = " of case ", .tail = "."};
    bool due_given = false;
    cases_ask_known(run, action_keys, ACTION_KEYS);
    draft.event.case_id = cases_words_id(run->reader, "case", true);
    draft.event.action = cases_words_id(run->reader, "number", false);
    due_given = cases_words_day(run->reader, "due", &draft.event.due) == ARGS_GIVEN;
    read_assignee(run, &draft);
    cases_ask_check_case(run, draft.event.case_id, &ask);
    name_action(run, &draft);
    keep_old(run, &draft, due_given, draft.event.assignee != 0u);
    what_room(run, &draft);
    record.parts[0] = draft.what;
    if (cases_ask_refused(run) || !cases_ask_emit(run, &record)) return;
    cases_ask_saved(run, &note, draft.event.action, draft.event.case_id);
}

typedef struct done_draft {
    cases_action_done event;
    const cases_file_action *found;
    core_str_t result;
} done_draft;

static void result_room(const cases_ask_run *run, done_draft *draft) {
    const cases_file_action *found = draft->found;
    if (found == NULL || args_failing(run->reader)) return;
    if (draft->result.ptr == NULL) draft->result = cases_file_action_result(run->facts.actions, found);
    draft->event.result_bytes = core_at_most_u16(draft->result.len, CASES_RESULT_MAX);
    if (cases_file_action_room(run->facts.actions, found->result_start, found->result_bytes) >= draft->result.len) return;
    cases_ask_limit(run, "Refused: the action texts are full; nothing was changed.");
}

void cases_ask_done(const cases_ask_run *run) {
    done_draft draft = {.event = {.editor = run->caller.person}};
    house_case_ask ask = {.action = HOUSE_CASE_COMPLETE_ACTION};
    cases_ask_record record = {.kind = CASES_ACTION_DONE, .fixed = &draft.event};
    cases_ask_note note = {.head = "Action ", .middle = " of case ", .tail = " is done."};
    bool done = true;
    cases_ask_known(run, done_keys, DONE_KEYS);
    draft.event.case_id = cases_words_id(run->reader, "case", true);
    draft.event.action = cases_words_id(run->reader, "number", true);
    draft.result = cases_words_text(run->reader, &result_rule);
    done = cases_words_flag(run->reader, "done", true);
    cases_ask_check_case(run, draft.event.case_id, &ask);
    find_action(run, draft.event.case_id, draft.event.action, &draft.found);
    result_room(run, &draft);
    draft.event.done = done ? 1u : 0u;
    record.parts[0] = draft.result;
    if (cases_ask_refused(run) || !cases_ask_emit(run, &record)) return;
    if (!done) note.tail = " is open again.";
    cases_ask_saved(run, &note, draft.event.action, draft.event.case_id);
}
