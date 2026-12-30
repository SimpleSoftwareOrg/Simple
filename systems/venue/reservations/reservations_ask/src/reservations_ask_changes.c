#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argtext/argtext.h"
#include "systems/venue/reservations/reservations_ask/src/reservations_ask_glue.h"

static const char *const reservations_ask_update_names[] = {"reservation_id", "table", "party_size", "arrival", "notes"};
static const char *const reservations_ask_cancel_names[] = {"reservation_id", "reason"};

static const args_keys reservations_ask_update_keys = {.names = reservations_ask_update_names, .count = 5,
                                                       .echo = ARGS_ECHO_SPACE_DASH, .before = "unknown argument ",
                                                       .after = ""};

static const args_keys reservations_ask_cancel_keys = {.names = reservations_ask_cancel_names, .count = 2,
                                                       .echo = ARGS_ECHO_SPACE_DASH, .before = "unknown argument ",
                                                       .after = ""};

static const args_field reservations_ask_reason_field = {.name = "reason", .missing = "reason: 1 to 128 bytes",
                                                         .wrong = "reason: 1 to 128 bytes", .bad = NULL, .low = 1,
                                                         .high = RESERVATIONS_REASON_MAX};

typedef struct reservations_ask_changed {
    args_rc table_given;
    args_rc notes_given;
    core_str_t table;
    core_str_t notes;
    reservations_ask_values values;
} reservations_ask_changed;

static bool reservations_ask_has_no_table(const reservations_ask_run *run, const uint8_t *identity) {
    static const char no_table[RESERVATIONS_TABLE_BYTES] = "none";
    resv_view_row row;
    if (!resv_view(run->book, identity, &row)) return false;
    return memcmp(row.core.table, no_table, RESERVATIONS_TABLE_BYTES) == 0;
}

static args_rc reservations_ask_new_table(const reservations_ask_run *run, const uint8_t *identity, core_str_t *table) {
    args_rc given = argtext_bytes(run->reader, &reservations_ask_table_optional, table);
    if (given != ARGS_GIVEN) return given;
    if (core_str_eq(*table, core_str_from_cstr("none")) && reservations_ask_has_no_table(run, identity)) return ARGS_ABSENT;
    reservations_ask_real_table(run, *table);
    return given;
}

static void reservations_ask_update_args(const reservations_ask_run *run, uint8_t *identity,
                                         reservations_ask_changed *changed) {
    reservations_ask_values *values = &changed->values;
    args_known(run->reader, &reservations_ask_update_keys);
    reservations_ask_reservation(run, identity);
    changed->table_given = reservations_ask_new_table(run, identity, &changed->table);
    values->party_given = args_i64(run->reader, &reservations_ask_party_field, &values->party);
    values->arrival_given = argday_arrival(run->reader, &reservations_ask_arrival_field, &values->arrival);
    changed->notes_given = argtext_bytes(run->reader, &reservations_ask_notes_field, &changed->notes);
    if (changed->table_given == ARGS_ABSENT && values->party_given == ARGS_ABSENT &&
        values->arrival_given == ARGS_ABSENT && changed->notes_given == ARGS_ABSENT) {
        args_fail(run->reader, "give at least one of table, party_size, arrival, notes");
    }
}

static bool reservations_ask_fill_update(reservations_update *request, const reservations_ask_changed *changed) {
    if (changed->table_given == ARGS_GIVEN) {
        request->fields |= RESERVATIONS_CHANGE_TABLE;
        reservations_ask_table_into(request->table, changed->table);
    }
    if (changed->values.party_given == ARGS_GIVEN) {
        request->fields |= RESERVATIONS_CHANGE_PARTY;
        request->party = changed->values.party > 0 ? core_at_most_u8((uint64_t)changed->values.party, RESERVATIONS_PARTY_MAX) : 0u;
    }
    if (changed->values.arrival_given == ARGS_GIVEN) {
        request->fields |= RESERVATIONS_CHANGE_ARRIVAL;
        request->arrival_min = changed->values.arrival;
    }
    if (changed->notes_given != ARGS_GIVEN) return true;
    request->fields |= RESERVATIONS_CHANGE_NOTES;
    return core_narrow_u16(changed->notes.len, &request->notes_bytes);
}

static void reservations_ask_send_update(const reservations_ask_run *run, const uint8_t *identity,
                                         const reservations_ask_changed *changed) {
    reservations_update request = {.call = *run->call};
    unsigned char *tail = NULL;
    memcpy(request.reservation, identity, RESERVATIONS_ID_BYTES);
    if (!reservations_ask_fill_update(&request, changed)) return;
    tail = reservations_ask_emit_update(run->out, &request, request.notes_bytes);
    if (tail == NULL) return;
    if (request.notes_bytes > 0u) memcpy(tail, changed->notes.ptr, request.notes_bytes);
    ev_commit(run->out);
}

void reservations_ask_update(const reservations_ask_run *run) {
    uint8_t identity[RESERVATIONS_ID_BYTES] = {0};
    reservations_ask_changed changed = {.table_given = ARGS_ABSENT, .notes_given = ARGS_ABSENT};
    reservations_answered answered = {.outcome = RESERVATIONS_OUTCOME_REFUSED};
    uint8_t reason = 0;
    reservations_ask_update_args(run, identity, &changed);
    if (args_failing(run->reader)) {
        reservations_ask_refuse(run);
        return;
    }
    reason = reservations_ask_late_reason(&changed.values);
    if (reason != 0u) {
        memcpy(answered.reservation, identity, RESERVATIONS_ID_BYTES);
        reservations_ask_late_refusal(run, &answered, reason);
        return;
    }
    reservations_ask_send_update(run, identity, &changed);
}

void reservations_ask_cancel(const reservations_ask_run *run) {
    reservations_cancel request = {.call = *run->call};
    core_str_t reason = {NULL, 0};
    unsigned char *tail = NULL;
    args_known(run->reader, &reservations_ask_cancel_keys);
    reservations_ask_reservation(run, request.reservation);
    reason = argtext_bytes_or(run->reader, &reservations_ask_reason_field, reason);
    if (args_failing(run->reader)) {
        reservations_ask_refuse(run);
        return;
    }
    if (!core_narrow_u16(reason.len, &request.reason_bytes)) return;
    tail = reservations_ask_emit_cancel(run->out, &request, request.reason_bytes);
    if (tail == NULL) return;
    memcpy(tail, reason.ptr, request.reason_bytes);
    ev_commit(run->out);
}

void reservations_ask_reinstate(const reservations_ask_run *run) {
    reservations_reinstate request = {.call = *run->call};
    args_known(run->reader, &reservations_ask_get_keys);
    reservations_ask_reservation(run, request.reservation);
    if (args_failing(run->reader)) {
        reservations_ask_refuse(run);
        return;
    }
    reservations_ask_emit_reinstate(run->out, &request);
}
