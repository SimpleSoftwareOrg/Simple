#include <string.h>

#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"

static const char *const LIMITS_KEYS[2] = {"missed_limit_s", "planning_window_days"};
static const char *const EDITOR_KEYS[2] = {"person", "role"};
static const char *const APPROVER_KEYS[2] = {"person", "enabled"};

static void posting_setup_emit_limits(posting_setup_run *run, const posting_answer_lines_limits *req) {
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .reason = POSTING_SETUP_REASON_OK,
                                     .text = "Updated editorial limits.\n"};
    if (req->has_missed) {
        editorial_missed_limit_set missed_ev = {.limit_s = req->missed};
        posting_setup_emit_missed_limit_set(run->out, &missed_ev);
    }
    if (req->has_window) {
        editorial_planning_window_set win_ev = {.days_before = req->window};
        if (!posting_setup_emit_planning_window_set(run->out, &win_ev)) return;
        posting_setup_finish_ahead(run, &spec, (drafting_outlook){.window_days = req->window});
        return;
    }
    posting_setup_finish(run, &spec);
}

void posting_setup_do_limits(posting_setup_run *run) {
    args_keys keys = {.names = LIMITS_KEYS, .count = sizeof LIMITS_KEYS / sizeof LIMITS_KEYS[0]};
    posting_answer_lines_limits req = {0};
    args_known(run->reader, &keys);
    if (!posting_answer_lines_read_limits(run->reader, &req)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_OUT_OF_RANGE,
                                  "Refused: provide missed_limit_s (60..604800) or planning_window_days (1..365).\n");
        return;
    }
    posting_setup_emit_limits(run, &req);
}

static bool posting_setup_editor_present(const posting_ask_access *access, uint32_t person) {
    return posting_ask_role_of(access, person) != POSTING_ROLE_NONE;
}

static void posting_setup_emit_editor(posting_setup_run *run, const editorial_posting_editor_set *event) {
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated editor role.\n"};
    if (event->role != POSTING_ROLE_NONE && !posting_setup_editor_present(run->facts.access, event->person) &&
        posting_ask_editor_count(run->facts.access) >= POSTING_ASK_EDITORS_CAP) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_REFUSED, POSTING_SETUP_REASON_FULL,
                                  "Refused: editors list is full (max 128).\n");
        return;
    }
    if (!posting_setup_emit_editor_set(run->out, event)) return;
    if (event->role < posting_ask_role_of(run->facts.access, event->person)) {
        posting_setup_finish_approver(run, &spec, event->person);
    } else {
        posting_setup_finish(run, &spec);
    }
}

void posting_setup_do_editors(posting_setup_run *run) {
    args_keys keys = {.names = EDITOR_KEYS, .count = sizeof EDITOR_KEYS / sizeof EDITOR_KEYS[0]};
    editorial_posting_editor_set event = {0};
    args_known(run->reader, &keys);
    if (!posting_answer_lines_read_editor(run->reader, &event)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_BAD_ARGS,
                                  "Refused: invalid editor role arguments.\n");
        return;
    }
    posting_setup_emit_editor(run, &event);
}

static void posting_setup_emit_approver(posting_setup_run *run, const editorial_posting_approver_set *event) {
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .text = "Updated approver right.\n"};
    if (event->enabled != 0u && !posting_ask_is_approver(run->facts.access, event->person) &&
        posting_ask_approver_count(run->facts.access) >= POSTING_ASK_APPROVERS_CAP) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_REFUSED, POSTING_SETUP_REASON_FULL,
                                  "Refused: approvers list is full (max 64).\n");
        return;
    }
    if (!posting_setup_emit_approver_set(run->out, event)) return;
    if (event->enabled == 0u && posting_ask_is_approver(run->facts.access, event->person)) {
        posting_setup_finish_approver(run, &spec, event->person);
    } else {
        posting_setup_finish(run, &spec);
    }
}

void posting_setup_do_approvers(posting_setup_run *run) {
    args_keys keys = {.names = APPROVER_KEYS, .count = sizeof APPROVER_KEYS / sizeof APPROVER_KEYS[0]};
    editorial_posting_approver_set event = {0};
    args_known(run->reader, &keys);
    if (!posting_answer_lines_read_approver(run->reader, &event)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_BAD_ARGS,
                                  "Refused: invalid approver arguments.\n");
        return;
    }
    posting_setup_emit_approver(run, &event);
}
