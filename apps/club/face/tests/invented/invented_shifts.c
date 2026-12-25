#include "apps/club/face/tests/invented/invented_shifts.h"

#include <string.h>

#include "apps/club/face/tests/invented/invented_calendar.h"
#include "apps/club/face/tests/invented/invented_calendar_internal.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/venue/people/catalog/people_catalog.h"
#include "systems/venue/staff/catalog/staff_catalog.h"

enum {
    INVENTED_SHIFTS_POS_BAR = 1u,
    INVENTED_SHIFTS_POS_DOOR = 2u,
    INVENTED_SHIFTS_POS_MANAGER = 3u,
    INVENTED_SHIFTS_PERSON_REMOVED = 7u,
    INVENTED_SHIFTS_PAY_BAR = 7000,
    INVENTED_SHIFTS_PAY_DOOR = 6000,
    INVENTED_SHIFTS_PAY_MANAGER = 8500,
    INVENTED_SHIFTS_MARK_PAY_TONIGHT = 43210,
    INVENTED_SHIFTS_MARK_PAY_NEXT = 54321,
    INVENTED_SHIFTS_FULL_LAST_EVENT = 46u,
    INVENTED_SHIFTS_PAYLOAD_BYTES = 192u
};

typedef struct invented_shifts_position_spec {
    uint8_t number;
    uint8_t reserved[3];
    int32_t pay_cents;
    const char *name;
} invented_shifts_position_spec;

typedef struct invented_shifts_row_spec {
    uint32_t event;
    uint32_t person;
    uint8_t position;
    uint8_t slot;
    uint8_t flags;
    uint8_t reserved;
    int16_t start_offset;
    int16_t end_offset;
    int32_t pay_cents;
    const char *note;
} invented_shifts_row_spec;

const invented_family invented_family_shifts = {.name = "shifts", .steps = NULL, .step_count = 0};

static const invented_shifts_position_spec INVENTED_SHIFTS_POSITIONS[3] = {
    {INVENTED_SHIFTS_POS_BAR, {0}, INVENTED_SHIFTS_PAY_BAR, "Bar"},
    {INVENTED_SHIFTS_POS_DOOR, {0}, INVENTED_SHIFTS_PAY_DOOR, "Door"},
    {INVENTED_SHIFTS_POS_MANAGER, {0}, INVENTED_SHIFTS_PAY_MANAGER, "Manager"}};

static const invented_shifts_row_spec INVENTED_SHIFTS_ROWS[9] = {
    {INVENTED_EVENT_LAST, 2u, INVENTED_SHIFTS_POS_BAR, 1u, 0u, 0u, -60, 60, SHIFTS_NO_PAY, NULL},
    {INVENTED_EVENT_LAST, 4u, INVENTED_SHIFTS_POS_DOOR, 1u, 0u, 0u, 0, 0, SHIFTS_NO_PAY, NULL},
    {INVENTED_EVENT_LAST, INVENTED_SHIFTS_PERSON_REMOVED, INVENTED_SHIFTS_POS_BAR, 2u, 0u, 0u, -60, 60, SHIFTS_NO_PAY,
     NULL},
    {INVENTED_EVENT_TONIGHT, 3u, INVENTED_SHIFTS_POS_BAR, 1u, 0u, 0u, -60, 60, SHIFTS_NO_PAY, NULL},
    {INVENTED_EVENT_TONIGHT, 2u, INVENTED_SHIFTS_POS_BAR, 2u, STAFF_ROW_PAY_FIXED, 0u, -60, 60,
     INVENTED_SHIFTS_MARK_PAY_TONIGHT, "MARKED_NOTE_TONIGHT_BAR"},
    {INVENTED_EVENT_TONIGHT, 0u, INVENTED_SHIFTS_POS_BAR, 3u, 0u, 0u, -60, 60, SHIFTS_NO_PAY, NULL},
    {INVENTED_EVENT_TONIGHT, 4u, INVENTED_SHIFTS_POS_DOOR, 1u, 0u, 0u, 0, 0, SHIFTS_NO_PAY, "MARKED_NOTE_TONIGHT_DOOR"},
    {INVENTED_EVENT_TONIGHT, 5u, INVENTED_SHIFTS_POS_MANAGER, 1u, 0u, 0u, -30, 90, SHIFTS_NO_PAY, NULL},
    {INVENTED_EVENT_NEXT_SOLD_OUT, 2u, INVENTED_SHIFTS_POS_BAR, 1u, STAFF_ROW_PAY_FIXED, 0u, -60, 29,
     INVENTED_SHIFTS_MARK_PAY_NEXT, "MARKED_NOTE_NEXT_BAR"}};

static const invented_shifts_row_spec INVENTED_SHIFTS_NEXT_ROWS[2] = {
    {INVENTED_EVENT_NEXT_PLAIN, 2u, INVENTED_SHIFTS_POS_BAR, 2u, 0u, 0u, -30, 0, SHIFTS_NO_PAY, NULL},
    {INVENTED_EVENT_NEXT_PLAIN, 4u, INVENTED_SHIFTS_POS_DOOR, 1u, 0u, 0u, 0, 0, SHIFTS_NO_PAY, NULL}};

static bool invented_shifts_words_valid(invented_words words) {
    return words == INVENTED_SHORT || words == INVENTED_LONG || words == INVENTED_HOSTILE || words == INVENTED_EMPTY ||
           words == INVENTED_FULL;
}

static void invented_shifts_add_person(venue_people_people *people, uint32_t number, const invented_person *source) {
    unsigned char buffer[INVENTED_SHIFTS_PAYLOAD_BYTES];
    size_t name_len = strlen(source->name);
    size_t email_len = strlen(source->email);
    if (name_len > PEOPLE_NAME_MAX || email_len > PEOPLE_EMAIL_MAX) {
        return;
    }
    people_added fact = {.person = number, .name_bytes = name_len & UINT16_MAX, .email_bytes = email_len & UINT16_MAX};
    ev_head head = {.len = (sizeof fact + name_len + email_len) & UINT32_MAX, .kind = PEOPLE_ADDED, .seq = 1};
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, &fact, sizeof fact);
    memcpy(buffer + sizeof fact, source->name, name_len);
    memcpy(buffer + sizeof fact + name_len, source->email, email_len);
    invented_calendar_fold_into(&venue_people_module, people, &head, buffer);
}

static void invented_shifts_remove_person(venue_people_people *people, uint32_t number) {
    people_removed fact = {.person = number, .reserved = 0u};
    ev_head head = {.len = sizeof fact, .kind = PEOPLE_REMOVED, .seq = 1};
    invented_calendar_fold_into(&venue_people_module, people, &head, &fact);
}

bool invented_shifts_people(venue_people_people *people) {
    if (people == NULL) {
        return false;
    }
    memset(people, 0, sizeof *people);
    for (uint32_t index = 0; index < INVENTED_PEOPLE; index++) {
        invented_shifts_add_person(people, index + 1u, &invented_people[index]);
    }
    invented_shifts_add_person(people, INVENTED_SHIFTS_PERSON_REMOVED, &invented_people[7]);
    invented_shifts_remove_person(people, INVENTED_SHIFTS_PERSON_REMOVED);
    return true;
}

static void invented_shifts_add_position(shifts_roster *roster, const invented_shifts_position_spec *spec) {
    staff_position fact;
    size_t name_len = strlen(spec->name);
    memset(&fact, 0, sizeof fact);
    fact.position = spec->number;
    fact.pay_cents = spec->pay_cents;
    if (name_len <= sizeof fact.name) {
        memcpy(fact.name, spec->name, name_len);
    }
    ev_head head = {.len = sizeof fact, .kind = STAFF_SHIFTS_POSITION_SET, .seq = 1};
    invented_calendar_fold_into(&shifts_module, roster, &head, &fact);
}

static void invented_shifts_add_note(shifts_roster *roster, const invented_shifts_row_spec *spec) {
    unsigned char buffer[INVENTED_SHIFTS_PAYLOAD_BYTES];
    size_t note_len = strlen(spec->note);
    if (note_len > SHIFTS_NOTE_BYTES) {
        return;
    }
    staff_note fact = {.position = spec->position, .slot = spec->slot, .note_bytes = note_len & UINT16_MAX};
    ev_head head = {.len = (sizeof fact + note_len) & UINT32_MAX, .kind = STAFF_SHIFTS_NOTE_SET, .seq = 1};
    invented_event_id(spec->event, fact.event);
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, &fact, sizeof fact);
    memcpy(buffer + sizeof fact, spec->note, note_len);
    invented_calendar_fold_into(&shifts_module, roster, &head, buffer);
}

static void invented_shifts_add_row(shifts_roster *roster, const invented_shifts_row_spec *spec) {
    staff_shift_row fact;
    ev_head head = {.len = sizeof fact, .kind = STAFF_SHIFTS_ROW_SET, .seq = 1};
    memset(&fact, 0, sizeof fact);
    invented_event_id(spec->event, fact.event);
    fact.position = spec->position;
    fact.slot = spec->slot;
    fact.flags = spec->flags;
    fact.person = spec->person;
    fact.start_offset = spec->start_offset;
    fact.end_offset = spec->end_offset;
    fact.pay_cents = spec->pay_cents;
    invented_calendar_fold_into(&shifts_module, roster, &head, &fact);
    if (spec->note != NULL) {
        invented_shifts_add_note(roster, spec);
    }
}

static void invented_shifts_add_full_rows(shifts_roster *roster) {
    for (uint32_t event = INVENTED_EVENT_LATER; event <= INVENTED_SHIFTS_FULL_LAST_EVENT; event++) {
        invented_shifts_row_spec spec = {event, 2u, INVENTED_SHIFTS_POS_BAR, 1u, 0u, 0u, 0, 0, SHIFTS_NO_PAY, NULL};
        invented_shifts_add_row(roster, &spec);
    }
}

static void invented_shifts_populate(invented_words words, shifts_roster *roster) {
    for (uint32_t index = 0; index < 9u; index++) {
        invented_shifts_add_row(roster, &INVENTED_SHIFTS_ROWS[index]);
    }
    for (uint32_t index = 0; index < 2u; index++) {
        invented_shifts_add_row(roster, &INVENTED_SHIFTS_NEXT_ROWS[index]);
    }
    if (words == INVENTED_FULL) {
        invented_shifts_add_full_rows(roster);
    }
}

bool invented_shifts_fill(invented_words words, shifts_roster *roster) {
    if (roster == NULL || !invented_shifts_words_valid(words)) {
        return false;
    }
    memset(roster, 0, sizeof *roster);
    for (uint32_t index = 0; index < 3u; index++) {
        invented_shifts_add_position(roster, &INVENTED_SHIFTS_POSITIONS[index]);
    }
    if (words != INVENTED_EMPTY) {
        invented_shifts_populate(words, roster);
    }
    return true;
}
