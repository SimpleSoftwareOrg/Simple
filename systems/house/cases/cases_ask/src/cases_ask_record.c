#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/house/cases/cases_ask/src/cases_ask_glue.h"

enum { PARTS = 3, PART_BYTES_MAX = CASES_ENTRY_TEXT_MAX };

static unsigned char *reserve(ev_out *out, const cases_ask_record *record, uint32_t tail_bytes) {
    switch (record->kind) {
    case CASES_PERSON_SET: return cases_ask_emit_person_set(out, record->fixed, tail_bytes);
    case CASES_PERSON_ROLE: return cases_ask_emit_person_role(out, record->fixed, tail_bytes);
    case CASES_RELATED: return cases_ask_emit_related(out, record->fixed, tail_bytes);
    case CASES_ENTRY_ADDED: return cases_ask_emit_entry_added(out, record->fixed, tail_bytes);
    case CASES_ACTION_SET: return cases_ask_emit_action_set(out, record->fixed, tail_bytes);
    case CASES_ACTION_DONE: return cases_ask_emit_action_done(out, record->fixed, tail_bytes);
    case CASES_OUTCOME_SET: return cases_ask_emit_outcome_set(out, record->fixed, tail_bytes);
    case CASES_ERASED: return cases_ask_emit_erased(out, record->fixed, tail_bytes);
    default: return NULL;
    }
}

bool cases_ask_emit(const cases_ask_run *run, const cases_ask_record *record) {
    uint32_t bytes = 0;
    unsigned char *tail = NULL;
    for (uint32_t part = 0; part < PARTS; part++) bytes += core_at_most_u32(record->parts[part].len, PART_BYTES_MAX);
    tail = reserve(run->out, record, bytes);
    if (tail == NULL) return false;
    bytes = 0;
    for (uint32_t part = 0; part < PARTS; part++) {
        uint32_t length = core_at_most_u32(record->parts[part].len, PART_BYTES_MAX);
        if (length == 0u) continue;
        memcpy(tail + bytes, record->parts[part].ptr, length);
        bytes += length;
    }
    ev_commit(run->out);
    return true;
}

void cases_ask_saved(const cases_ask_run *run, cases_ask_note *note, uint32_t first, uint32_t second) {
    note->first = first;
    note->second = second;
    run->seen->items = 1;
    cases_ask_noted(run, note);
}
