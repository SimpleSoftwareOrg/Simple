#include "systems/house/cases/cases_file/src/cases_file_glue.h"
#include "systems/house/cases/cases_file/tests/cases_file_kit.h"

#include <string.h>

static _Alignas(8) unsigned char kit_payload[FILE_KIT_PAYLOAD_BYTES];
static uint64_t kit_seq = 1;

static uint32_t length_of(const char *text) {
    return text == NULL ? 0u : (strlen(text) & UINT32_MAX);
}

static uint32_t with_tail(const void *event, uint32_t fixed, const char *first, const char *second) {
    uint32_t one = length_of(first);
    uint32_t two = length_of(second);
    memcpy(kit_payload, event, fixed);
    if (one > 0u) memcpy(kit_payload + fixed, first, one);
    if (two > 0u) memcpy(kit_payload + fixed + one, second, two);
    return fixed + one + two;
}

static void file_kit_fold_people_text(cases_people *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == CASES_PERSON_SET) {
        cases_person_set event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
        memcpy(&event, payload, sizeof event);
        cases_file_people_on_person_set(state, head, &event, tail);
    } else if (head->kind == CASES_ERASED) {
        cases_erased event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
        memcpy(&event, payload, sizeof event);
        cases_file_people_on_erased(state, head, &event, tail);
    }
}

static void file_kit_fold_people(cases_people *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == CASES_PERSON_ROLE) {
        cases_person_role event;
        memcpy(&event, payload, sizeof event);
        cases_file_people_on_person_role(state, head, &event);
    } else if (head->kind == CASES_RELATED) {
        cases_related event;
        memcpy(&event, payload, sizeof event);
        cases_file_people_on_related(state, head, &event);
    } else {
        file_kit_fold_people_text(state, head, payload);
    }
}

static void file_kit_fold_actions(cases_actions *state, const ev_head *head, const unsigned char *payload) {
    if (head->kind == CASES_ACTION_SET) {
        cases_action_set event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
        memcpy(&event, payload, sizeof event);
        cases_file_actions_on_action_set(state, head, &event, tail);
    } else if (head->kind == CASES_ACTION_DONE) {
        cases_action_done event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
        memcpy(&event, payload, sizeof event);
        cases_file_actions_on_action_done(state, head, &event, tail);
    } else if (head->kind == CASES_OUTCOME_SET) {
        cases_outcome_set event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
        memcpy(&event, payload, sizeof event);
        cases_file_actions_on_outcome_set(state, head, &event, tail);
    }
}

void file_kit_fold(cases_file_state *state, uint16_t kind, const void *payload, uint32_t bytes) {
    ev_head head = {.len = bytes, .kind = kind, .seq = kit_seq, .time_us = 1797000000000000};
    kit_seq++;
    file_kit_fold_people(&state->people, &head, payload);
    if (kind == CASES_ENTRY_ADDED) {
        cases_entry_added event;
        uint32_t fixed = sizeof event;
        ev_bytes tail = {.bytes = (const unsigned char *)payload + fixed, .len = bytes - fixed};
        memcpy(&event, payload, sizeof event);
        cases_file_entries_on_entry_added(&state->entries, &head, &event, tail);
    }
    file_kit_fold_actions(&state->actions, &head, payload);
}

void file_kit_person_set(cases_file_state *state, const file_kit_person *person) {
    cases_person_set event = {.profile = person->profile, .editor = FILE_KIT_EDITOR,
                              .alias_bytes = length_of(person->alias) & UINT16_MAX,
                              .description_bytes = length_of(person->description) & UINT16_MAX,
                              .contacts_bytes = length_of(person->contacts) & UINT16_MAX};
    uint32_t bytes = with_tail(&event, sizeof event, person->alias, person->description);
    uint32_t contacts = length_of(person->contacts);
    if (contacts > 0u) memcpy(kit_payload + bytes, person->contacts, contacts);
    file_kit_fold(state, CASES_PERSON_SET, kit_payload, bytes + contacts);
}

void file_kit_alias(cases_file_state *state, uint32_t profile, const char *alias) {
    file_kit_person person = {.profile = profile, .alias = alias};
    file_kit_person_set(state, &person);
}

void file_kit_role(cases_file_state *state, uint32_t case_id, uint32_t profile, uint8_t role) {
    cases_person_role event = {.case_id = case_id, .profile = profile, .editor = FILE_KIT_EDITOR, .role = role};
    file_kit_fold(state, CASES_PERSON_ROLE, &event, sizeof event);
}

void file_kit_relate(cases_file_state *state, uint32_t case_id, uint32_t other, uint8_t related) {
    cases_related event = {.case_id = case_id, .other = other, .editor = FILE_KIT_EDITOR, .related = related};
    file_kit_fold(state, CASES_RELATED, &event, sizeof event);
}

void file_kit_entry(cases_file_state *state, uint32_t case_id, uint32_t entry, const char *text) {
    cases_entry_added event = {.at_us = 1797000000000000, .case_id = case_id, .entry = entry, .recorder = FILE_KIT_EDITOR,
                               .text_bytes = length_of(text) & UINT16_MAX, .source = CASES_SOURCE_STAFF};
    file_kit_fold(state, CASES_ENTRY_ADDED, kit_payload, with_tail(&event, sizeof event, text, NULL));
}

void file_kit_action(cases_file_state *state, uint32_t case_id, uint32_t action, const char *what) {
    cases_action_set event = {.case_id = case_id, .action = action, .editor = FILE_KIT_EDITOR, .assignee = 2,
                              .what_bytes = length_of(what) & UINT16_MAX};
    file_kit_fold(state, CASES_ACTION_SET, kit_payload, with_tail(&event, sizeof event, what, NULL));
}

void file_kit_due(cases_file_state *state, uint32_t case_id, uint32_t action, int32_t due) {
    cases_action_set event = {.case_id = case_id, .action = action, .editor = FILE_KIT_EDITOR, .due = due, .what_bytes = 4};
    file_kit_fold(state, CASES_ACTION_SET, kit_payload, with_tail(&event, sizeof event, "Call", NULL));
}

void file_kit_done(cases_file_state *state, uint32_t case_id, uint32_t action, const char *result) {
    cases_action_done event = {.case_id = case_id, .action = action, .editor = FILE_KIT_EDITOR,
                               .result_bytes = length_of(result) & UINT16_MAX, .done = 1};
    file_kit_fold(state, CASES_ACTION_DONE, kit_payload, with_tail(&event, sizeof event, result, NULL));
}

void file_kit_outcome(cases_file_state *state, const file_kit_ban *ban) {
    cases_outcome_set event = {.case_id = ban->case_id, .profile = ban->profile, .editor = FILE_KIT_EDITOR,
                               .ban_from = ban->from, .ban_to = ban->until, .outcome = ban->outcome, .ban_scope = ban->scope,
                               .series_count = ban->series_count, .authority_bytes = length_of(ban->authority) & UINT16_MAX,
                               .reference_bytes = length_of(ban->reference) & UINT16_MAX};
    memset(event.series, 0xA5, (size_t)ban->series_count * (CASES_SERIES_BYTES / CASES_SERIES));
    file_kit_fold(state, CASES_OUTCOME_SET, kit_payload, with_tail(&event, sizeof event, ban->authority, ban->reference));
}

void file_kit_erase_profile(cases_file_state *state, uint32_t profile) {
    cases_erased event = {.target = profile, .editor = FILE_KIT_EDITOR, .target_kind = CASES_TARGET_PROFILE, .reason_bytes = 6};
    file_kit_fold(state, CASES_ERASED, kit_payload, with_tail(&event, sizeof event, "asked.", NULL));
}

bool file_kit_is(core_str_t text, const char *expected) {
    return text.len == strlen(expected) && (text.len == 0u || memcmp(text.ptr, expected, text.len) == 0);
}
