#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/argday/argday.h"
#include "lib/view/argtext/argtext.h"
#include "systems/venue/reservations/reservations_ask/src/reservations_ask_glue.h"

enum { GUEST_NAME_AT = 0, PHONE_AT = 1, EMAIL_AT = 2, NOTES_AT = 3, RESERVATIONS_ASK_BOOK_TEXTS = 4 };

static const char *const reservations_ask_book_names[] = {"event_id",   "date",  "table", "party_size", "arrival",
                                                          "guest_name", "phone", "email", "notes",      "language"};

static const args_keys reservations_ask_book_keys = {.names = reservations_ask_book_names, .count = 10,
                                                     .echo = ARGS_ECHO_SPACE_DASH, .before = "unknown argument ",
                                                     .after = ""};

static const args_field reservations_ask_table_required = {.name = "table", .missing = "table: 1 to 16 bytes",
                                                           .wrong = "table: 1 to 16 bytes", .bad = NULL, .low = 1,
                                                           .high = RESERVATIONS_TABLE_BYTES};

static const args_field reservations_ask_party_required = {.name = "party_size",
                                                           .missing = "party_size: an integer from 2 to 6",
                                                           .wrong = "party_size: an integer from 2 to 6", .bad = NULL,
                                                           .low = INT64_MIN, .high = INT64_MAX};

static const args_field reservations_ask_arrival_required = {
    .name = "arrival", .missing = "arrival: expected HH:MM from 00:00 to 23:59",
    .wrong = "arrival: expected HH:MM from 00:00 to 23:59", .bad = NULL, .low = 0, .high = 0};

static const args_field reservations_ask_texts[RESERVATIONS_ASK_BOOK_TEXTS] = {
    {.name = "guest_name", .missing = "guest_name: 1 to 128 bytes", .wrong = "guest_name: 1 to 128 bytes",
     .bad = NULL, .low = 1, .high = RESERVATIONS_NAME_MAX},
    {.name = "phone", .missing = NULL, .wrong = "phone: at most 32 bytes", .bad = NULL, .low = 0,
     .high = RESERVATIONS_PHONE_MAX},
    {.name = "email", .missing = NULL, .wrong = "email: at most 128 bytes", .bad = NULL, .low = 0,
     .high = RESERVATIONS_EMAIL_MAX},
    {.name = "notes", .missing = NULL, .wrong = "notes: at most 1024 bytes", .bad = NULL, .low = 0,
     .high = RESERVATIONS_NOTES_MAX},
};

static const args_field reservations_ask_language_field = {.name = "language", .missing = NULL,
                                                           .wrong = "language: two lowercase letters such as en",
                                                           .bad = NULL, .low = 0, .high = 0};

typedef struct reservations_ask_booking {
    reservations_ask_target target;
    core_str_t table;
    reservations_ask_values values;
    core_str_t texts[RESERVATIONS_ASK_BOOK_TEXTS];
    core_str_t language;
} reservations_ask_booking;

static void reservations_ask_book_args(const reservations_ask_run *run, reservations_ask_booking *booking) {
    reservations_ask_values *values = &booking->values;
    core_str_t language = {NULL, 0};
    args_known(run->reader, &reservations_ask_book_keys);
    reservations_ask_target_of(run, &booking->target);
    if (!args_failing(run->reader)) reservations_ask_event_of(run, &booking->target);
    if (argtext_bytes(run->reader, &reservations_ask_table_required, &booking->table) == ARGS_GIVEN) {
        reservations_ask_real_table(run, booking->table);
    }
    values->party_given = args_i64(run->reader, &reservations_ask_party_required, &values->party);
    values->arrival_given = argday_arrival(run->reader, &reservations_ask_arrival_required, &values->arrival);
    for (size_t index = 0; index < RESERVATIONS_ASK_BOOK_TEXTS; index++) {
        booking->texts[index] = argtext_bytes_or(run->reader, &reservations_ask_texts[index], booking->texts[index]);
    }
    if (argtext_language(run->reader, &reservations_ask_language_field, &language) == ARGS_GIVEN) booking->language = language;
}

static bool reservations_ask_fill_book(reservations_book *request, const reservations_ask_booking *booking) {
    memcpy(request->event, booking->target.event, RESERVATIONS_ID_BYTES);
    reservations_ask_table_into(request->table, booking->table);
    request->party = booking->values.party > 0 ? core_at_most_u8((uint64_t)booking->values.party, RESERVATIONS_PARTY_MAX) : 0u;
    request->arrival_min = booking->values.arrival;
    memcpy(request->lang, booking->language.ptr, RESERVATIONS_LANG_BYTES);
    return core_narrow_u16(booking->texts[GUEST_NAME_AT].len, &request->name_bytes) &&
           core_narrow_u16(booking->texts[PHONE_AT].len, &request->phone_bytes) &&
           core_narrow_u16(booking->texts[EMAIL_AT].len, &request->email_bytes) &&
           core_narrow_u16(booking->texts[NOTES_AT].len, &request->notes_bytes);
}

static void reservations_ask_send_book(const reservations_ask_run *run, const reservations_ask_booking *booking) {
    reservations_book request = {.call = *run->call};
    unsigned char *tail;
    if (!reservations_ask_fill_book(&request, booking)) return;
    tail = reservations_ask_emit_book(run->out, &request, (uint32_t)request.name_bytes + request.phone_bytes +
                                                                           request.email_bytes + request.notes_bytes);
    if (tail == NULL) return;
    for (size_t index = 0; index < RESERVATIONS_ASK_BOOK_TEXTS; index++) {
        if (booking->texts[index].len == 0u) continue;
        memcpy(tail, booking->texts[index].ptr, booking->texts[index].len);
        tail += booking->texts[index].len;
    }
    ev_commit(run->out);
}

void reservations_ask_book(const reservations_ask_run *run) {
    reservations_ask_booking booking = {.target = {.target = RESERVATIONS_TARGET_NONE}, .language = {"en", RESERVATIONS_LANG_BYTES}};
    reservations_answered answered = {.outcome = RESERVATIONS_OUTCOME_REFUSED};
    uint8_t reason = 0;
    reservations_ask_book_args(run, &booking);
    if (args_failing(run->reader)) {
        reservations_ask_refuse(run);
        return;
    }
    reason = reservations_ask_late_reason(&booking.values);
    if (reason != 0u) {
        memcpy(answered.event, booking.target.event, RESERVATIONS_ID_BYTES);
        reservations_ask_late_refusal(run, &answered, reason);
        return;
    }
    reservations_ask_send_book(run, &booking);
}
