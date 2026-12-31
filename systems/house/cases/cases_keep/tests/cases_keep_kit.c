#include "systems/house/cases/cases_keep/src/cases_keep_glue.h"
#include "systems/house/cases/cases_keep/tests/cases_keep_kit.h"

#include <string.h>

#include "lib/sim/testfit/testfit.h"

#include "systems/house/foreign/house_foreign.h"

static _Alignas(8) unsigned char kit_payload[KIT_PAYLOAD_BYTES];
const int64_t cases_kit_time_us = 1797000000000000;
static uint64_t kit_seq = 1;
static int64_t kit_time = 1797000000000000;

static uint32_t length_of(const char *text) {
    return text == NULL ? 0u : testfit_u32(strlen(text));
}

uint32_t cases_kit_payload(const cases_kit_case *spec, unsigned char *payload, uint32_t cap) {
    uint32_t title = length_of(spec->title);
    uint32_t description = length_of(spec->description);
    cases_case_set event = {.case_id = spec->case_id, .number = spec->number, .editor = spec->editor, .assignee = spec->assignee,
                            .night = spec->night, .status = spec->status, .place = spec->place, .reason = spec->reason,
                            .title_bytes = testfit_u16(title), .description_bytes = testfit_u16(description)};
    if (sizeof event + title + description > cap) return 0;
    memcpy(payload, &event, sizeof event);
    if (title > 0u) memcpy(payload + sizeof event, spec->title, title);
    if (description > 0u) memcpy(payload + sizeof event + title, spec->description, description);
    return testfit_u32(sizeof event + title + description);
}

void cases_kit_at(int64_t time_us) {
    kit_time = time_us;
}

static void cases_kit_fold_book_tail(cases_book *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == CASES_CASE_SET) {
        cases_case_set event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
        memcpy(&event, payload, sizeof event);
        cases_keep_book_on_case_set(state, head, &event, tail);
    } else if (head->kind == CASES_ERASED) {
        cases_erased event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
        memcpy(&event, payload, sizeof event);
        cases_keep_book_on_erased(state, head, &event, tail);
    }
}

static void cases_kit_fold_book_people(cases_book *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == HOUSE_FOREIGN_PEOPLE_EMAIL_SET) {
        people_email_set event;
        memcpy(&event, payload, sizeof event);
        cases_keep_book_on_email_set(state, head, &event);
    } else if (head->kind == HOUSE_FOREIGN_PEOPLE_REMOVED) {
        people_removed event;
        memcpy(&event, payload, sizeof event);
        cases_keep_book_on_removed(state, head, &event);
    } else {
        cases_kit_fold_book_tail(state, head, payload);
    }
}

static void cases_kit_fold_book(cases_book *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == CASES_ACCESS_SET) {
        cases_access_set event;
        memcpy(&event, payload, sizeof event);
        cases_keep_book_on_access_set(state, head, &event);
    } else if (head->kind == EV_KIND_STARTED) {
        ev_started event;
        memcpy(&event, payload, sizeof event);
        cases_keep_book_on_started(state, head, &event);
    } else {
        cases_kit_fold_book_people(state, head, payload);
    }
}

static void cases_kit_fold_text(cases_text *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == CASES_CASE_SET) {
        cases_case_set event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
        memcpy(&event, payload, sizeof event);
        cases_keep_text_on_case_set(state, head, &event, tail);
    } else if (head->kind == CASES_ERASED) {
        cases_erased event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
        memcpy(&event, payload, sizeof event);
        cases_keep_text_on_erased(state, head, &event, tail);
    }
}

void cases_kit_fold(cases_keep_state *state, uint16_t kind, const void *payload, uint32_t bytes) {
    ev_head head = {.len = bytes, .kind = kind, .seq = kit_seq, .time_us = kit_time};
    kit_seq++;
    cases_kit_fold_book(&state->book, &head, payload);
    cases_kit_fold_text(&state->text, &head, payload);
}

void cases_kit_set(cases_keep_state *state, const cases_kit_case *spec) {
    uint32_t bytes = cases_kit_payload(spec, kit_payload, sizeof kit_payload);
    cases_kit_fold(state, CASES_CASE_SET, kit_payload, bytes);
}

void cases_kit_open(cases_keep_state *state, uint32_t case_id, const char *title, const char *description) {
    cases_kit_case spec = {.case_id = case_id, .number = 2026000u + (case_id % 999u) + 1u, .editor = KIT_EDITOR,
                           .status = CASES_STATUS_OPEN, .place = CASES_PLACE_INSIDE, .reason = CASES_REASON_LEGAL_EVIDENCE,
                           .title = title, .description = description};
    cases_kit_set(state, &spec);
}

void cases_kit_grant(cases_keep_state *state, uint32_t case_id, uint32_t person, uint8_t level) {
    cases_access_set event = {.case_id = case_id, .person = person, .editor = KIT_EDITOR, .level = level};
    cases_kit_fold(state, CASES_ACCESS_SET, &event, sizeof event);
}

void cases_kit_grant_until(cases_keep_state *state, uint32_t case_id, uint32_t person, int32_t end_day) {
    cases_access_set event = {.case_id = case_id, .person = person, .editor = KIT_EDITOR, .end_day = end_day, .level = CASES_LEVEL_VIEW};
    cases_kit_fold(state, CASES_ACCESS_SET, &event, sizeof event);
}

void cases_kit_erase(cases_keep_state *state, uint32_t case_id) {
    cases_erased event = {.target = case_id, .editor = KIT_EDITOR, .target_kind = CASES_TARGET_CASE, .reason_bytes = 6};
    memcpy(kit_payload, &event, sizeof event);
    memcpy(kit_payload + sizeof event, "asked.", 6);
    cases_kit_fold(state, CASES_ERASED, kit_payload, sizeof event + 6u);
}

void cases_kit_person_gone(cases_keep_state *state, uint32_t person, bool removed) {
    people_removed gone = {.person = person};
    people_email_set changed = {.person = person, .email_bytes = 0};
    if (removed) {
        cases_kit_fold(state, HOUSE_FOREIGN_PEOPLE_REMOVED, &gone, sizeof gone);
        return;
    }
    cases_kit_fold(state, HOUSE_FOREIGN_PEOPLE_EMAIL_SET, &changed, sizeof changed);
}

void cases_kit_started(cases_keep_state *state, uint64_t starts) {
    ev_started event = {.starts = starts};
    cases_kit_fold(state, EV_KIND_STARTED, &event, sizeof event);
}

static bool grants_sound(const cases_book *book) {
    for (uint32_t index = 0; index < book->grant_count; index++) {
        const cases_keep_grant *grant = &book->grants[index];
        const cases_keep_case *found = cases_keep_find(book, grant->case_id);
        if (found == NULL || found->erased != 0u || grant->person == 0u || grant->level == 0u || grant->level > 2u) return false;
        if (cases_keep_case_grants(book, grant->case_id) > CASES_KEEP_CASE_GRANTS) return false;
    }
    return true;
}

static bool pool_sound(const cases_text *text) {
    uint32_t total = 0;
    if (text->used > CASES_KEEP_POOL_BYTES || text->count > CASES_KEEP_CASES) return false;
    for (uint32_t index = 0; index < text->count; index++) {
        const cases_text_entry *entry = &text->entries[index];
        uint32_t bytes = (uint32_t)entry->title_bytes + entry->description_bytes;
        if (bytes > 0u && (entry->start > text->used || bytes > text->used - entry->start)) return false;
        total += bytes;
    }
    uint32_t end = text->used < CASES_KEEP_POOL_BYTES - KIT_TAIL_CHECKED ? text->used + KIT_TAIL_CHECKED : CASES_KEEP_POOL_BYTES;
    for (uint32_t place = text->used; place < end; place++) {
        if (text->pool[place] != 0) return false;
    }
    return total == text->used;
}

bool cases_kit_sound(const cases_keep_state *state) {
    if (state->book.count > CASES_KEEP_CASES || state->book.grant_count > CASES_KEEP_GRANTS) return false;
    return grants_sound(&state->book) && pool_sound(&state->text);
}
