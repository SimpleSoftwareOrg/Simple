#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

enum { POSTING_CLEAR_REASON_MAX = 11 };

static const char *const CLEAR_NAMES[] = {"site_id", "site", "reason", "stop_reason"};
static const args_keys CLEAR_KEYS = {.names = CLEAR_NAMES, .count = 4, .echo = ARGS_ECHO_NONE};
static const args_field CLEAR_SITE_ID = {.name = "site_id", .wrong = "bad", .low = 1, .high = UINT16_MAX};
static const args_field CLEAR_SITE = {.name = "site", .wrong = "bad", .low = 1, .high = UINT16_MAX};
static const args_field CLEAR_REASON = {.name = "reason", .wrong = "bad", .low = 1, .high = POSTING_CLEAR_REASON_MAX};
static const args_field CLEAR_STOP = {.name = "stop_reason", .wrong = "bad", .low = 1, .high = POSTING_CLEAR_REASON_MAX};

static bool clear_read_one(const posting_ask_run *run, const args_field *primary, const args_field *alias,
                           uint64_t *out) {
    uint64_t primary_value = 0;
    uint64_t alias_value = 0;
    args_rc primary_rc = args_u64(run->reader, primary, &primary_value);
    args_rc alias_rc = args_u64(run->reader, alias, &alias_value);
    if (args_failing(run->reader)) return false;
    if (primary_rc == ARGS_GIVEN && alias_rc == ARGS_GIVEN) {
        args_fail(run->reader, "bad");
        return false;
    }
    if (primary_rc != ARGS_GIVEN && alias_rc != ARGS_GIVEN) {
        args_fail(run->reader, "bad");
        return false;
    }
    *out = primary_rc == ARGS_GIVEN ? primary_value : alias_value;
    return true;
}

static bool clear_parse(const posting_ask_run *run, uint16_t *site_id, uint8_t *reason) {
    uint64_t site_raw = 0;
    uint64_t reason_raw = 0;
    if (!args_known(run->reader, &CLEAR_KEYS) ||
        !clear_read_one(run, &CLEAR_SITE_ID, &CLEAR_SITE, &site_raw) ||
        !clear_read_one(run, &CLEAR_REASON, &CLEAR_STOP, &reason_raw)) {
        return false;
    }
    return posting_values_narrow_u16((size_t)site_raw, site_id) && posting_values_narrow_u8(reason_raw, reason);
}

void posting_ask_do_clear(const posting_ask_run *run) {
    editorial_desk_cleared event = {0};
    uint16_t site_id = 0;
    uint8_t reason = 0;
    posting_ask_answer_spec spec;
    if (!clear_parse(run, &site_id, &reason)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        return;
    }
    event.person = run->call->ticket.person;
    event.site_id = site_id;
    event.reason = reason;
    if (!posting_ask_emit_desk_cleared(run->out, &event)) return;
    spec = (posting_ask_answer_spec){.revision = (uint32_t)site_id, .count = reason,
                                     .outcome = POSTING_OUTCOME_OK,
                                     .audit_outcome = POSTING_AUDIT_ALLOWED};
    posting_ask_emit_reply(run, &spec);
}
