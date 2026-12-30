#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_request/posting_request.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

static const char *const NOTE_NAMES[] = {"post_id", "reason_code", "note"};

static const args_keys NOTE_KEYS = {.names = NOTE_NAMES, .count = 3, .echo = ARGS_ECHO_NONE};

static const args_field POST_ID_FIELD = {.name = "post_id", .missing = "bad", .wrong = "bad"};
static const args_field REASON_FIELD = {.name = "reason_code", .missing = NULL, .wrong = "bad", .low = 1, .high = 4};
static const args_field NOTE_FIELD = {.name = "note", .missing = NULL, .wrong = "bad"};

static bool parse_note_tail(args_reader *reader, editorial_note_wanted *event, core_str_t *note,
                            uint8_t *out_reason) {
    args_rc note_rc = args_string(reader, &NOTE_FIELD, note);
    if (note_rc == ARGS_FAILED) { *out_reason = POSTING_REASON_BAD_ARGS; return false; }
    if (note_rc == ARGS_GIVEN && note->len > EDITORIAL_NOTE_MAX) {
        *out_reason = POSTING_REASON_TOO_LONG;
        return false;
    }
    return posting_values_narrow_u16(note_rc == ARGS_GIVEN ? note->len : 0, &event->note_bytes);
}

bool posting_request_read_note(args_reader *reader, editorial_note_wanted *event, core_str_t *note, uint8_t *out_reason) {
    core_str_t post_raw = {NULL, 0};
    uint64_t reason_val = 1u;
    args_known(reader, &NOTE_KEYS);
    if (args_string(reader, &POST_ID_FIELD, &post_raw) != ARGS_GIVEN ||
        !posting_fields_parse_hex(post_raw, event->post_id, EDITORIAL_ID_BYTES)) {
        *out_reason = POSTING_REASON_BAD_ARGS;
        return false;
    }
    if (args_u64(reader, &REASON_FIELD, &reason_val) == ARGS_FAILED) {
        *out_reason = POSTING_REASON_BAD_ARGS;
        return false;
    }
    if (!posting_values_narrow_u8(reason_val, &event->reason)) {
        *out_reason = POSTING_REASON_BAD_ARGS;
        return false;
    }
    return parse_note_tail(reader, event, note, out_reason);
}
