#include <string.h>

#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"

static const char *const LIMITS_KEYS[2] = {"missed_limit_s", "planning_window_days"};
static const char *const EDITOR_KEYS[2] = {"person", "role"};
static const char *const APPROVER_KEYS[2] = {"person", "enabled"};

static const args_field FIELD_MISSED = {"missed_limit_s", NULL,
    "Refused: missed_limit_s must be 60..604800 seconds.\n", "Refused: missed_limit_s must be 60..604800 seconds.\n",
    EDITORIAL_MISSED_LIMIT_MIN_S, EDITORIAL_MISSED_LIMIT_MAX_S};
static const args_field FIELD_WINDOW = {"planning_window_days", NULL,
    "Refused: planning_window_days must be 1..365 days.\n", "Refused: planning_window_days must be 1..365 days.\n",
    EDITORIAL_PLANNING_WINDOW_MIN_DAYS, EDITORIAL_PLANNING_WINDOW_MAX_DAYS};
static const args_field FIELD_PERSON = {"person", "Refused: person is required (1..4294967295).\n",
    "Refused: person must be 1..4294967295.\n", "Refused: person must be 1..4294967295.\n", 1, UINT32_MAX};
static const args_field FIELD_ROLE = {"role", "Refused: role is required (0..2).\n",
    "Refused: role must be 0, 1, or 2.\n", "Refused: role must be 0, 1, or 2.\n", 0, POSTING_ROLE_EDITOR};
static const args_field FIELD_ENABLED = {"enabled", "Refused: enabled boolean is required.\n",
    "Refused: enabled must be true or false.\n", "Refused: enabled must be true or false.\n", 0, 0};
typedef struct posting_setup_limits_req { uint32_t missed; uint16_t window; bool has_missed, has_window; } posting_setup_limits_req;

static void posting_setup_emit_limits(posting_setup_run *run, const posting_setup_limits_req *req) {
    posting_setup_audit_spec spec = {.outcome = EDITORIAL_SETUP_OUTCOME_ALLOWED, .reason = POSTING_SETUP_REASON_OK,
                                     .text = "Updated editorial limits.\n"};
    if (req->has_missed) {
        editorial_missed_limit_set missed_ev = {.limit_s = req->missed};
        if (!posting_setup_emit_missed_limit_set(run->out, &missed_ev)) return;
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
    args_keys keys = {.names = LIMITS_KEYS, .count = 2u};
    uint64_t raw_missed = 0u, raw_window = 0u;
    posting_setup_limits_req req = {0};
    (void)args_known(run->reader, &keys);
    req.has_missed = args_u64(run->reader, &FIELD_MISSED, &raw_missed) == ARGS_GIVEN;
    req.has_window = args_u64(run->reader, &FIELD_WINDOW, &raw_window) == ARGS_GIVEN;
    if (args_failing(run->reader) || (!req.has_missed && !req.has_window)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_OUT_OF_RANGE,
                                  "Refused: provide missed_limit_s (60..604800) or planning_window_days (1..365).\n");
        return;
    }
    (void)posting_values_narrow_u32(raw_missed, &req.missed);
    (void)posting_values_narrow_u16(raw_window, &req.window);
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
    if (event->role < posting_ask_role_of(run->facts.access, event->person)) posting_setup_finish_approver(run, &spec, event->person);
    else posting_setup_finish(run, &spec);
}

void posting_setup_do_editors(posting_setup_run *run) {
    args_keys keys = {.names = EDITOR_KEYS, .count = 2u};
    uint64_t raw_person = 0u, raw_role = 0u;
    editorial_posting_editor_set event = {0};
    (void)args_known(run->reader, &keys);
    (void)args_u64(run->reader, &FIELD_PERSON, &raw_person);
    (void)args_u64(run->reader, &FIELD_ROLE, &raw_role);
    if (args_failing(run->reader) || !posting_values_narrow_u32(raw_person, &event.person) ||
        !posting_values_narrow_u8(raw_role, &event.role)) {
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
    if (event->enabled == 0u && posting_ask_is_approver(run->facts.access, event->person)) posting_setup_finish_approver(run, &spec, event->person);
    else posting_setup_finish(run, &spec);
}

void posting_setup_do_approvers(posting_setup_run *run) {
    args_keys keys = {.names = APPROVER_KEYS, .count = 2u};
    uint64_t raw_person = 0u;
    bool enabled = false;
    editorial_posting_approver_set event = {0};
    (void)args_known(run->reader, &keys);
    (void)args_u64(run->reader, &FIELD_PERSON, &raw_person);
    (void)args_bool(run->reader, &FIELD_ENABLED, &enabled);
    if (args_failing(run->reader) || !posting_values_narrow_u32(raw_person, &event.person)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_BAD_ARGS,
                                  "Refused: invalid approver arguments.\n");
        return;
    }
    event.enabled = enabled ? 1u : 0u;
    posting_setup_emit_approver(run, &event);
}
