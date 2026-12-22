#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static const char *const WAITING_NAMES[] = {"offset", "limit"};
static const char *const SHOW_NAMES[] = {"post_id"};
static const char *const WHERE_NAMES[] = {"event_id"};

static const args_keys WAITING_KEYS = {.names = WAITING_NAMES, .count = 2, .echo = ARGS_ECHO_NONE};
static const args_keys SHOW_KEYS = {.names = SHOW_NAMES, .count = 1, .echo = ARGS_ECHO_NONE};
static const args_keys WHERE_KEYS = {.names = WHERE_NAMES, .count = 1, .echo = ARGS_ECHO_NONE};
static const args_keys EMPTY_KEYS = {.names = NULL, .count = 0, .echo = ARGS_ECHO_NONE};

static const args_field OFFSET_FIELD = {.name = "offset", .missing = NULL, .wrong = "bad",
                                        .low = 0, .high = POSTING_ASK_WAIT_OFFSET_MAX};
static const args_field LIMIT_FIELD = {.name = "limit", .missing = NULL, .wrong = "bad",
                                       .low = 1, .high = POSTING_ASK_WAIT_LIMIT_MAX};
static const args_field POST_ID_FIELD = {.name = "post_id", .missing = "bad", .wrong = "bad"};
static const args_field EVENT_ID_FIELD = {.name = "event_id", .missing = "bad", .wrong = "bad"};

void posting_ask_do_waiting(const posting_ask_run *run) {
    uint64_t offset = 0;
    uint64_t limit = POSTING_ASK_WAIT_LIMIT_MAX;
    uint32_t off_u32 = 0;
    uint16_t lim_u16 = 0;
    posting_ask_answer_spec spec;
    if (!args_known(run->reader, &WAITING_KEYS) || args_u64(run->reader, &OFFSET_FIELD, &offset) == ARGS_FAILED ||
        args_u64(run->reader, &LIMIT_FIELD, &limit) == ARGS_FAILED ||
        !posting_values_narrow_u32((size_t)offset, &off_u32) || !posting_values_narrow_u16((size_t)limit, &lim_u16)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        return;
    }
    spec = (posting_ask_answer_spec){.revision = off_u32, .count = lim_u16,
                                     .outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED};
    posting_ask_emit_reply(run, &spec);
}

void posting_ask_do_show(const posting_ask_run *run) {
    core_str_t raw = {NULL, 0};
    uint8_t post_id[EDITORIAL_ID_BYTES];
    const posts_entry *entry;
    posting_ask_answer_spec spec;
    if (!args_known(run->reader, &SHOW_KEYS) || args_string(run->reader, &POST_ID_FIELD, &raw) != ARGS_GIVEN ||
        !posting_fields_parse_hex(raw, post_id, EDITORIAL_ID_BYTES)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        return;
    }
    entry = posts_find(run->facts.posts, post_id);
    if (entry == NULL) {
        posting_ask_refuse(run, post_id, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
        return;
    }
    spec = (posting_ask_answer_spec){.post_id = entry->post_id, .event_id = entry->event_id,
                                     .revision = entry->revision, .outcome = POSTING_OUTCOME_OK,
                                     .audit_outcome = POSTING_AUDIT_ALLOWED, .has_blob = 1u};
    posting_ask_emit_reply(run, &spec);
}

void posting_ask_do_where(const posting_ask_run *run) {
    core_str_t raw = {NULL, 0};
    uint8_t event_id[EDITORIAL_ID_BYTES];
    size_t found;
    uint16_t shown = 0;
    posting_ask_answer_spec spec;
    if (!args_known(run->reader, &WHERE_KEYS) || args_string(run->reader, &EVENT_ID_FIELD, &raw) != ARGS_GIVEN ||
        !posting_fields_parse_hex(raw, event_id, EDITORIAL_ID_BYTES)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        return;
    }
    found = posts_for_event(run->facts.posts, event_id, NULL, 0);
    if (found == 0) { posting_ask_refuse(run, NULL, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_EVENT_NOT_FOUND); return; }
    if (!posting_values_narrow_u16(found > UINT16_MAX ? UINT16_MAX : found, &shown)) return;
    spec = (posting_ask_answer_spec){.event_id = event_id, .count = shown,
                                     .outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED};
    posting_ask_emit_reply(run, &spec);
}

void posting_ask_do_alerts(const posting_ask_run *run) {
    uint64_t offset = 0;
    uint64_t limit = POSTING_ASK_WAIT_LIMIT_MAX;
    uint32_t off_u32 = 0;
    uint16_t lim_u16 = 0;
    posting_ask_answer_spec spec;
    if (!args_known(run->reader, &WAITING_KEYS) || args_u64(run->reader, &OFFSET_FIELD, &offset) == ARGS_FAILED ||
        args_u64(run->reader, &LIMIT_FIELD, &limit) == ARGS_FAILED ||
        !posting_values_narrow_u32((size_t)offset, &off_u32) || !posting_values_narrow_u16((size_t)limit, &lim_u16)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        return;
    }
    spec = (posting_ask_answer_spec){.revision = off_u32, .count = lim_u16,
                                     .outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED};
    posting_ask_emit_reply(run, &spec);
}

void posting_ask_do_waiting_all(const posting_ask_run *run) {
    posting_ask_answer_spec spec;
    if (!args_known(run->reader, &EMPTY_KEYS)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        return;
    }
    spec = (posting_ask_answer_spec){.outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED};
    posting_ask_emit_reply(run, &spec);
}
