#include "apps/club/face/tests/face_day_stage.h"

#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { STAGE_ID_BYTES = 16, STAGE_FAR_HOUR = 22, STAGE_FAR_HOURS = 6, STAGE_SOLD_OUT = 1, STAGE_WORDS_BYTES = 60, STAGE_PRICE = 1500 };

typedef struct stage_event {
    const char *title;
    const char *day;
    int32_t from_hour;
    int32_t hours;
} stage_event;

static const stage_event stage_events[STAGE_EVENTS] = {
    [STAGE_YESTERDAY] = {"Paper Moon", "2027-01-14", 22, 11},
    [STAGE_TODAY] = {"Lantern Night", "2027-01-15", 22, 6},
    [STAGE_TOMORROW] = {"Velvet Hour", "2027-01-16", 20, 4},
    [STAGE_TOMORROW_LATE] = {"Quiet Garden", "2027-01-16", 23, 6},
    [STAGE_IN_A_WEEK] = {"Glass Harbour", "2027-01-22", 22, 6},
};

const face_day_texts face_day_stage_plain = {
    .line_up = "Aster and Birch", .about = "Slow music until late, two bars open.", .dress = "black", .ticket = "Early entry"};

static face_day_stage stage_one;

int64_t face_day_stage_utc(const char *day, int32_t hour) {
    int32_t number = 0;
    if (!eutime_day_from_text(core_str_from_cstr(day), &number)) return 0;
    return eutime_local_to_utc(number, hour * STAGE_HOUR, VENUE_CALENDAR_UTC_OFFSET_S);
}

static void stage_id(uint32_t event, uint8_t identity[STAGE_ID_BYTES]) {
    memset(identity, 0, STAGE_ID_BYTES);
    identity[0] = testfit_u8(event + 1u);
}

static void stage_text(char *place, size_t capacity, core_str_t text) {
    memset(place, 0, capacity);
    memcpy(place, text.ptr, text.len < capacity ? text.len : capacity);
}

void face_day_stage_call(uint32_t event, core_str_t title) {
    stage_text(stage_one.calendar.events[event].name, VENUE_CALENDAR_TEXT, title);
}

void face_day_stage_position(uint8_t number, core_str_t name) {
    shifts_position *position = &stage_one.roster.position[number - 1];
    position->number = number;
    position->pay_cents = SHIFTS_NO_PAY;
    stage_text(position->name, sizeof position->name, name);
}

static void stage_put_event(uint32_t event, int64_t start_utc, int32_t hours) {
    venue_calendar_entry *entry = &stage_one.calendar.events[event];
    entry->used = 1;
    stage_id(event, entry->core.event_id);
    entry->core.start_utc = start_utc;
    entry->core.end_utc = start_utc + (int64_t)hours * STAGE_HOUR;
    entry->core.brand = 1;
    entry->core.status = VENUE_CALENDAR_STATUS_PUBLISHED;
    stage_one.calendar.n_events++;
}

static void stage_put_shift(uint32_t event, uint8_t position, uint32_t person) {
    shifts_entry *entry = &stage_one.roster.event[event];
    if (entry->n_rows == 0) {
        stage_id(event, entry->identity);
        entry->start_utc = stage_one.calendar.events[event].core.start_utc;
        entry->end_utc = stage_one.calendar.events[event].core.end_utc;
        entry->state = SHIFTS_ENTRY_OPEN;
        stage_one.roster.n_events++;
    }
    entry->row[entry->n_rows] = (shifts_row){.position = position, .slot = 1, .flags = STAFF_ROW_PAY_FIXED, .person = person, .pay_cents = STAGE_PAY};
    entry->n_rows++;
}

static void stage_put_person(uint32_t number, const char *name) {
    venue_people_person *person = &stage_one.people.person[number - 1];
    person->number = number;
    person->active = 1;
    stage_text(person->name, sizeof person->name, core_str_from_cstr(name));
    stage_one.people.n_people = number;
}

face_day_stage *face_day_stage_begin(void) {
    memset(&stage_one, 0, sizeof stage_one);
    stage_one.without = "";
    stage_one.short_by_one = "";
    stage_put_person(STAGE_ANNA, "Anna Example");
    stage_put_person(STAGE_BORIS, "Boris Example");
    face_day_stage_position(STAGE_BAR, core_str_from_cstr("Bar"));
    face_day_stage_position(STAGE_DOOR, core_str_from_cstr("Door"));
    for (uint32_t event = 0; event < STAGE_EVENTS; event++) {
        const stage_event *known = &stage_events[event];
        stage_put_event(event, face_day_stage_utc(known->day, known->from_hour), known->hours);
        face_day_stage_call(event, core_str_from_cstr(known->title));
        stage_put_shift(event, STAGE_BAR, STAGE_ANNA);
    }
    stage_put_shift(STAGE_TOMORROW, STAGE_DOOR, STAGE_BORIS);
    return &stage_one;
}

void face_day_stage_nights(uint32_t count) {
    int64_t first = face_day_stage_utc("2027-01-17", STAGE_FAR_HOUR);
    for (uint32_t night = 0; night < count; night++) {
        uint32_t event = STAGE_EVENTS + night;
        stage_put_event(event, first + (int64_t)night * 24 * STAGE_HOUR, STAGE_FAR_HOURS);
        face_day_stage_call(event, core_str_from_cstr("Open Table"));
        stage_put_shift(event, STAGE_BAR, STAGE_ANNA);
    }
}

static void stage_fold(const ev_entry *entry, const void *payload, uint32_t bytes) {
    const ev_selector *roster = &shifts_module.selectors[0];
    const ev_head head = {.len = bytes, .seq = 1, .time_us = INT64_MIN};
    for (uint16_t index = 0; index < roster->fold_count; index++) {
        const ev_fold *fold = &roster->folds[index];
        if (fold->entry == entry) fold->fold(&stage_one.roster, &head, payload);
    }
}

void face_day_stage_remove(uint32_t event) {
    const calendar_event_set core = stage_one.calendar.events[event].core;
    calendar_drop_event removed;
    memcpy(removed.event_id, core.event_id, sizeof removed.event_id);
    stage_fold(&calendar_event_set_entry, &core, sizeof core);
    stage_fold(&calendar_event_removed_entry, &removed, sizeof removed);
    memset(&stage_one.calendar.events[event], 0, sizeof stage_one.calendar.events[event]);
}

void face_day_stage_forget_night(uint32_t event) {
    for (uint32_t index = 0; index < SHIFTS_TIMES_CAP; index++) {
        shifts_time *held = &stage_one.roster.time[index];
        if (memcmp(held->identity, stage_one.roster.event[event].identity, sizeof held->identity) == 0) *held = (shifts_time){0};
    }
}

void face_day_stage_start(uint32_t event) {
    stage_one.roster.event[event].state = SHIFTS_ENTRY_FROZEN;
}

void face_day_stage_move(uint32_t event, const char *day, int32_t from_hour, int32_t hours) {
    venue_calendar_entry *entry = &stage_one.calendar.events[event];
    entry->core.start_utc = face_day_stage_utc(day, from_hour);
    entry->core.end_utc = entry->core.start_utc + (int64_t)hours * STAGE_HOUR;
    stage_one.roster.event[event].start_utc = entry->core.start_utc;
    stage_one.roster.event[event].end_utc = entry->core.end_utc;
}

void face_day_stage_work_until(uint32_t event, int16_t minutes) {
    stage_one.roster.event[event].row[0].end_offset = minutes;
}

static uint8_t stage_ticket(calendar_ticket_row *ticket, core_str_t name, int64_t price) {
    stage_text(ticket->name_en, sizeof ticket->name_en, name);
    ticket->en_len = testfit_u8(name.len < sizeof ticket->name_en ? name.len : sizeof ticket->name_en);
    ticket->price = price;
    return 1;
}

static uint16_t stage_words(char *place, const char *words) {
    core_str_t text = core_str_from_cstr(words);
    stage_text(place, STAGE_WORDS_BYTES, text);
    return testfit_u16(text.len < STAGE_WORDS_BYTES ? text.len : STAGE_WORDS_BYTES);
}

void face_day_stage_texts(uint32_t event, const face_day_texts *texts) {
    venue_calendar_content_entry *entry = &stage_one.content.entries[stage_one.content.n_entries];
    memset(entry, 0, sizeof *entry);
    stage_id(event, entry->event_id);
    entry->used = 1;
    entry->has_content = 1;
    entry->has_tickets = 1;
    entry->djs_bytes = stage_words(entry->djs, texts->line_up);
    entry->short_description_en_bytes = stage_words(entry->short_description_en, texts->about);
    entry->dress_code_bytes = stage_words(entry->dress_code, texts->dress);
    entry->tickets_count = stage_ticket(&entry->tickets[0], core_str_from_cstr(texts->ticket), STAGE_PRICE);
    entry->tickets_count += stage_ticket(&entry->tickets[1], core_str_from_cstr("Couple"), STAGE_PRICE * 2);
    entry->tickets[1].per_couple = 1;
    stage_one.content.n_entries++;
}

void face_day_stage_sell_out(uint32_t event) {
    stage_one.calendar.events[event].core.flags |= STAGE_SOLD_OUT;
}

void face_day_stage_cancel(uint32_t event) {
    stage_one.calendar.events[event].core.status = VIEW_SHIFTS_CANCELLED;
}

static const void *stage_know_place(const face_day_stage *stage, const char *name, size_t *bytes) {
    *bytes = sizeof(house_roles_book);
    if (strcmp(name, "house.roles") == 0) return stage->roles;
    *bytes = sizeof(knowhow_book);
    if (strcmp(name, "knowhow.book") == 0) return stage->articles;
    *bytes = sizeof(knowhow_text);
    if (strcmp(name, "knowhow.text") == 0) return stage->article_text;
    *bytes = sizeof(knowhow_receipts);
    return strcmp(name, "knowhow.receipts") == 0 ? stage->receipts : NULL;
}

static const void *stage_place(const face_day_stage *stage, const char *name, size_t *bytes) {
    const void *know = stage_know_place(stage, name, bytes);
    if (know != NULL) return know;
    *bytes = sizeof stage->calendar;
    if (strcmp(name, "venue.calendar") == 0) return &stage->calendar;
    *bytes = sizeof stage->content;
    if (strcmp(name, "venue.calendar_content") == 0) return &stage->content;
    *bytes = sizeof stage->people;
    if (strcmp(name, "venue.people") == 0) return &stage->people;
    *bytes = sizeof(items_menu);
    if (strcmp(name, "pos.menu") == 0) return stage->menu;
    *bytes = sizeof(recipes_book);
    if (strcmp(name, "recipes.book") == 0) return stage->recipes;
    *bytes = sizeof stage->roster;
    return strcmp(name, "staff.roster") == 0 ? &stage->roster : NULL;
}

const void *face_day_stage_state(void *context, const char *name, size_t bytes) {
    face_day_stage *stage = context;
    size_t held = 0;
    const void *place = stage_place(stage, name, &held);
    if (place == NULL) stage->strange++;
    if (strcmp(name, stage->short_by_one) == 0) held--;
    return strcmp(name, stage->without) == 0 || held != bytes ? NULL : place;
}
