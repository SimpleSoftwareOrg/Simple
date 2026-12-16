#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { OUTCOME_KEYS = 10, OUTCOMES = 5, SCOPES = 2, SERIES_TEXT_MAX = 160 };

static const char *const outcome_keys[OUTCOME_KEYS] = {"case", "profile", "outcome", "day", "from",
                                                       "until", "scope", "series", "authority", "reference"};
static const char *const outcome_words[OUTCOMES] = {"withdrawn", "talked", "warned", "banned", "reported"};
static const char *const scope_words[SCOPES] = {"all", "series"};
static const cases_words_choice outcome_choice = {.name = "outcome", .words = outcome_words,
                                                .wrong = "outcome must be withdrawn, talked, warned, banned or reported",
                                                .count = OUTCOMES, .first = 1};
static const cases_words_choice scope_choice = {.name = "scope", .words = scope_words, .wrong = "scope must be all or series",
                                              .count = SCOPES, .first = CASES_BAN_ALL};
static const cases_words_text_rule authority_rule = {
    .name = "authority", .wrong = "authority must be at most 160 bytes of text without control characters",
    .most = CASES_AUTHORITY_MAX};
static const cases_words_text_rule reference_rule = {
    .name = "reference", .wrong = "reference must be at most 160 bytes of text without control characters",
    .most = CASES_REFERENCE_MAX};
static const cases_words_text_rule series_rule = {
    .name = "series", .wrong = "series must be 1 to 4 calendar series ids of 32 hex digits, separated by spaces",
    .most = SERIES_TEXT_MAX};

typedef struct outcome_draft {
    cases_outcome_set event;
    core_str_t authority;
    core_str_t reference;
    core_str_t series;
    bool day_given;
    bool from_given;
    bool until_given;
    bool authority_given;
    bool reference_given;
} outcome_draft;

static void read_outcome(const cases_ask_run *run, outcome_draft *draft) {
    uint8_t picked = cases_words_pick(run->reader, &outcome_choice);
    if (picked == 0u && !args_failing(run->reader)) {
        args_fail(run->reader, "outcome is required: withdrawn, talked, warned, banned or reported");
    }
    draft->event.outcome = picked > 0u ? (picked - 1u) & UINT8_MAX : 0u;
    draft->event.day = run->today;
    draft->day_given = cases_words_day(run->reader, "day", &draft->event.day) == ARGS_GIVEN;
    draft->from_given = cases_words_day(run->reader, "from", &draft->event.ban_from) == ARGS_GIVEN;
    draft->until_given = cases_words_day(run->reader, "until", &draft->event.ban_to) == ARGS_GIVEN;
    draft->event.ban_scope = cases_words_pick(run->reader, &scope_choice);
    (void)cases_words_text(run->reader, &series_rule, &draft->series);
    draft->authority_given = cases_words_text(run->reader, &authority_rule, &draft->authority) == ARGS_GIVEN;
    draft->reference_given = cases_words_text(run->reader, &reference_rule, &draft->reference) == ARGS_GIVEN;
}

static void keep_ban(outcome_draft *draft, const cases_file_outcome *found) {
    if (!draft->from_given) draft->event.ban_from = found->ban_from;
    if (!draft->until_given) draft->event.ban_to = found->ban_to;
    if (draft->event.ban_scope == 0u) draft->event.ban_scope = found->ban_scope;
    draft->from_given = true;
    draft->until_given = true;
    if (draft->series.ptr != NULL || draft->event.ban_scope != CASES_BAN_SERIES) return;
    draft->event.series_count = found->series_count;
    memcpy(draft->event.series, found->series, sizeof draft->event.series);
}

static void keep_old(const cases_ask_run *run, outcome_draft *draft) {
    const cases_file_outcome *found = cases_file_outcome_of(run->facts.actions, draft->event.case_id, draft->event.profile);
    if (args_failing(run->reader) || found == NULL || found->outcome != draft->event.outcome) return;
    if (!draft->day_given) draft->event.day = found->day;
    if (cases_file_ban_holds(found)) keep_ban(draft, found);
}

static void check_no_ban(const cases_ask_run *run, const outcome_draft *draft) {
    if (draft->from_given || draft->until_given || draft->event.ban_scope != 0u || draft->series.ptr != NULL) {
        args_fail(run->reader, "from, until, scope and series are only for a ban");
    }
}

static void check_series(const cases_ask_run *run, outcome_draft *draft) {
    if (draft->event.ban_scope != CASES_BAN_SERIES) {
        if (draft->series.ptr != NULL) args_fail(run->reader, "series is only for a ban with scope series");
        return;
    }
    if (draft->series.ptr == NULL && draft->event.series_count > 0u) return;
    if (!cases_file_show_series(draft->series, draft->event.series, &draft->event.series_count)) args_fail(run->reader, series_rule.wrong);
}

static void check_ban(const cases_ask_run *run, outcome_draft *draft) {
    if (args_failing(run->reader)) return;
    if (draft->event.outcome != CASES_OUTCOME_BANNED) {
        check_no_ban(run, draft);
        return;
    }
    if (!draft->from_given || !draft->until_given) {
        args_fail(run->reader, "a ban needs from and until, its first and last night");
        return;
    }
    if (draft->event.ban_from > draft->event.ban_to) args_fail(run->reader, "until must be on or after from");
    if (draft->event.ban_scope == 0u) draft->event.ban_scope = CASES_BAN_ALL;
    check_series(run, draft);
}

static void check_link(const cases_ask_run *run, const outcome_draft *draft) {
    cases_ask_kept_profile(run, draft->event.profile);
    if (args_failing(run->reader)) return;
    if (cases_file_link_of(run->facts.people, draft->event.case_id, draft->event.profile) != NULL) return;
    cases_ask_outcome(run, CASES_SEEN_INVALID);
    cases_ask_fail_number(run->reader, "profile ", draft->event.profile, " is not part of this case; set its role first");
}

static void keep_texts(const cases_ask_run *run, outcome_draft *draft, const cases_file_outcome *found) {
    core_str_t old = {0};
    if (found != NULL) old = cases_file_outcome_text(run->facts.actions, found);
    if (old.ptr == NULL || old.len < found->authority_bytes) return;
    if (!draft->authority_given) draft->authority = (core_str_t){.ptr = old.ptr, .len = found->authority_bytes};
    if (draft->reference_given) return;
    draft->reference = (core_str_t){.ptr = old.ptr + found->authority_bytes, .len = old.len - found->authority_bytes};
}

static void outcome_room(const cases_ask_run *run, outcome_draft *draft) {
    const cases_actions *actions = run->facts.actions;
    const cases_file_outcome *found = cases_file_outcome_of(actions, draft->event.case_id, draft->event.profile);
    uint32_t held = found == NULL ? 0u : (uint32_t)found->authority_bytes + found->reference_bytes;
    keep_texts(run, draft, found);
    draft->event.authority_bytes = draft->authority.len & UINT16_MAX;
    draft->event.reference_bytes = draft->reference.len & UINT16_MAX;
    if (args_failing(run->reader)) return;
    if (found == NULL && cases_file_bounded(actions->outcome_count, CASES_FILE_OUTCOMES) >= CASES_FILE_OUTCOMES) {
        cases_ask_limit(run, "Refused: the case files hold 256 outcomes, the most they can; nothing was changed.");
        return;
    }
    if (cases_file_action_room(actions, found == NULL ? 0u : found->start, held) >= draft->authority.len + draft->reference.len) return;
    cases_ask_limit(run, "Refused: the outcome texts are full; nothing was changed.");
}

static void fill_recorded(rows *builder, const void *subject) {
    const outcome_draft *draft = subject;
    const cases_outcome_set *event = &draft->event;
    cases_file_outcome shown = {.ban_from = event->ban_from, .ban_to = event->ban_to, .outcome = event->outcome,
                                .ban_scope = event->ban_scope, .series_count = event->series_count};
    memcpy(shown.series, event->series, sizeof shown.series);
    rows_begin(builder, CASES_ASK_SHAPE_LINE);
    rows_literal(builder, "Recorded the outcome for profile ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, event->profile);
    rows_literal(builder, " in case ");
    rows_unsigned(builder, CASES_ASK_KEY_NUMBER, event->case_id);
    rows_literal(builder, ": ");
    cases_file_show_put_outcome(builder, &shown);
    cases_file_show_put_told(builder, draft->authority, draft->reference);
    rows_literal(builder, "; decided on ");
    cases_words_put_day(builder, event->day);
    rows_literal(builder, ".\n");
}

void cases_ask_set_outcome(const cases_ask_run *run) {
    outcome_draft draft = {.event = {.editor = run->caller.person}};
    house_case_ask ask = {.action = HOUSE_CASE_SET_OUTCOME};
    cases_ask_record record = {.kind = CASES_OUTCOME_SET, .fixed = &draft.event};
    rows_reply reply = {.fill = fill_recorded, .subject = &draft};
    cases_ask_known(run, outcome_keys, OUTCOME_KEYS);
    (void)cases_words_id(run->reader, "case", true, &draft.event.case_id);
    (void)cases_words_id(run->reader, "profile", true, &draft.event.profile);
    read_outcome(run, &draft);
    (void)cases_ask_case(run, draft.event.case_id, &ask);
    check_link(run, &draft);
    keep_old(run, &draft);
    check_ban(run, &draft);
    outcome_room(run, &draft);
    record.parts[0] = draft.authority;
    record.parts[1] = draft.reference;
    if (cases_ask_refused(run) || !cases_ask_emit(run, &record)) return;
    run->seen->items = 1;
    cases_ask_reply(run, &reply);
}
