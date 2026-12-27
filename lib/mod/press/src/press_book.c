#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/press/src/press_glue.h"

static bool press_caps_valid(uint32_t book_cap, uint32_t open_cap, uint32_t timeout_s) {
    if (open_cap == 0u || open_cap > PRESS_OPEN_MAX) return false;
    if (book_cap < open_cap || book_cap > PRESS_BOOK_MAX) return false;
    return timeout_s > 0u;
}

static bool press_rule_range_valid(const press_rule *rule) {
    if (rule->family < 1u || rule->family > PRESS_FAMILY_MAX) return false;
    if (rule->action < 1u || rule->action > PRESS_ACTION_MAX) return false;
    if (rule->address.system < 1u || rule->address.system > CALL_SYSTEM_MAX) return false;
    return rule->address.slot >= 1u && rule->address.slot <= CALL_SLOT_MAX;
}

static bool press_rule_valid(const press_rule *rule) {
    if (!press_rule_range_valid(rule)) return false;
    return rule->tool <= CALL_TOOL_MAX && rule->at_once <= 1u && rule->reserved == 0u;
}

bool press_settings_init(press_settings *settings, uint32_t book_cap, uint32_t open_cap, uint32_t timeout_s) {
    if (settings == NULL || !press_caps_valid(book_cap, open_cap, timeout_s)) return false;
    memset(settings, 0, sizeof *settings);
    settings->book_cap = book_cap;
    settings->open_cap = open_cap;
    settings->timeout_s = timeout_s;
    return true;
}

bool press_settings_add(press_settings *settings, const press_rule *rule) {
    if (settings == NULL || rule == NULL || !press_rule_valid(rule)) return false;
    if (settings->row_count >= PRESS_TABLE_MAX) return false;
    if (press_find_rule(settings, rule->family, rule->action) != NULL) return false;
    settings->rows[settings->row_count] = *rule;
    settings->row_count++;
    return true;
}

bool press_state_init(press_state *state, const press_settings *settings) {
    if (state == NULL || settings == NULL || settings->row_count > PRESS_TABLE_MAX) return false;
    if (!press_caps_valid(settings->book_cap, settings->open_cap, settings->timeout_s)) return false;
    memset(state, 0, sizeof *state);
    state->settings = *settings;
    state->book.book_cap = settings->book_cap;
    state->book.open_cap = settings->open_cap;
    state->book.timeout_s = settings->timeout_s;
    return true;
}

bool press_book_configured(const press_book *book) {
    return press_caps_valid(book->book_cap, book->open_cap, book->timeout_s);
}

bool press_conn_valid(uint64_t conn, uint64_t starts) {
    if (conn >> PRESS_CONN_MARK_BIT != PRESS_CONN_MARK || starts < 1u || starts > PRESS_STARTS_MAX) return false;
    return ((conn >> PRESS_CONN_STARTS_BIT) & PRESS_STARTS_MAX) == starts;
}

bool press_number_nonzero(const uint8_t number[PRESS_NUMBER_BYTES]) {
    for (uint32_t index = 0; index < PRESS_NUMBER_BYTES; index++) {
        if (number[index] != 0u) return true;
    }
    return false;
}

static bool press_asked_meta_valid(const press_asked *event) {
    if (event->person == 0u || event->signin != 0u) return false;
    if (event->family < 1u || event->family > PRESS_FAMILY_MAX) return false;
    if (event->action < 1u || event->action > PRESS_ACTION_MAX) return false;
    if (event->kind < PRESS_KIND_ASKED || event->kind > PRESS_KIND_AT_ONCE) return false;
    return event->reserved[0] == 0u && event->reserved[1] == 0u;
}

bool press_asked_sound(const press_asked *event, const unsigned char *tail, uint32_t tail_bytes) {
    if (!press_number_nonzero(event->number) || !press_conn_valid(event->conn, event->starts)) return false;
    if (!press_asked_meta_valid(event)) return false;
    if (event->args_bytes != tail_bytes || tail_bytes > PRESS_ARGS_NOW_MAX) return false;
    return tail_bytes == 0u || tail != NULL;
}

bool press_answered_sound(const press_answered *event) {
    if (!press_number_nonzero(event->number) || event->reason != 0u) return false;
    if (event->outcome < PRESS_OUTCOME_DONE || event->outcome > PRESS_OUTCOME_WAITS) return false;
    for (uint32_t index = 0; index < PRESS_ANSWERED_RESERVED_BYTES; index++) {
        if (event->reserved[index] != 0u) return false;
    }
    return true;
}

uint32_t press_find_number(const press_book *book, const uint8_t number[PRESS_NUMBER_BYTES]) {
    for (uint32_t index = 0; index < book->book_cap; index++) {
        const press_row *row = &book->rows[index];
        if (row->born != 0u && memcmp(row->number, number, PRESS_NUMBER_BYTES) == 0) return index;
    }
    return PRESS_BOOK_MAX;
}

uint32_t press_find_conn(const press_book *book, uint64_t conn) {
    for (uint32_t index = 0; index < book->book_cap; index++) {
        const press_row *row = &book->rows[index];
        if (row->born != 0u && row->conn == conn) return index;
    }
    return PRESS_BOOK_MAX;
}

void press_mark_of(uint8_t mark[PRESS_MARK_BYTES], const press_wanted *wanted) {
    static const unsigned char nothing[1] = {0};
    uint8_t parts[SHA256_BYTES + PRESS_SHOWN_BYTES];
    uint8_t whole[SHA256_BYTES] = {0};
    bool hashed = sha256_of(wanted->args_bytes > 0u ? wanted->args : nothing, wanted->args_bytes, parts);
    memcpy(parts + SHA256_BYTES, wanted->shown, PRESS_SHOWN_BYTES);
    hashed = hashed && sha256_of(parts, sizeof parts, whole);
    memset(mark, 0, PRESS_MARK_BYTES);
    if (hashed) memcpy(mark, whole, PRESS_MARK_BYTES);
}

bool press_taken(const press_book *book, const press_asked *event) {
    return press_find_number(book, event->number) < book->book_cap || press_find_conn(book, event->conn) < book->book_cap;
}

const press_rule *press_find_rule(const press_settings *settings, uint16_t family, uint16_t action) {
    uint32_t count = settings->row_count <= PRESS_TABLE_MAX ? settings->row_count : PRESS_TABLE_MAX;
    for (uint32_t index = 0; index < count; index++) {
        const press_rule *rule = &settings->rows[index];
        if (rule->family == family && rule->action == action) return rule;
    }
    return NULL;
}

bool press_has_room(const press_book *book) {
    return book != NULL && press_book_configured(book) && book->open_count < book->open_cap;
}

bool press_person_waits(const press_book *book, uint32_t person) {
    if (book == NULL || !press_book_configured(book) || person == 0u) return false;
    for (uint32_t index = 0; index < book->book_cap; index++) {
        const press_row *row = &book->rows[index];
        if (row->born != 0u && row->person == person && row->outcome == 0u) return true;
    }
    return false;
}

static press_status press_status_of_outcome(uint8_t outcome) {
    switch (outcome) {
    case 0u: return PRESS_STATUS_OPEN;
    case PRESS_OUTCOME_DONE: return PRESS_STATUS_DONE;
    case PRESS_OUTCOME_REFUSED: return PRESS_STATUS_REFUSED;
    case PRESS_OUTCOME_NOT_KNOWN: return PRESS_STATUS_NOT_KNOWN;
    case PRESS_OUTCOME_WAITS: return PRESS_STATUS_WAITS;
    default: return PRESS_STATUS_UNKNOWN;
    }
}

static bool press_wanted_whole(const press_wanted *wanted) {
    if (wanted == NULL || wanted->number == NULL || wanted->shown == NULL || wanted->person == 0u) return false;
    return (wanted->args != NULL || wanted->args_bytes == 0u) && press_number_nonzero(wanted->number);
}

static bool press_same_thing(const press_row *row, const press_wanted *wanted) {
    uint8_t mark[PRESS_MARK_BYTES];
    if (row->family != wanted->family || row->action != wanted->action) return false;
    press_mark_of(mark, wanted);
    return memcmp(row->mark, mark, sizeof mark) == 0;
}

press_status press_lookup(const press_book *book, const press_wanted *wanted) {
    uint32_t index;
    const press_row *row;
    if (book == NULL || !press_book_configured(book) || !press_wanted_whole(wanted)) return PRESS_STATUS_UNKNOWN;
    index = press_find_number(book, wanted->number);
    if (index >= book->book_cap) return PRESS_STATUS_UNKNOWN;
    row = &book->rows[index];
    if (row->person != wanted->person) return PRESS_STATUS_UNKNOWN;
    return press_same_thing(row, wanted) ? press_status_of_outcome(row->outcome) : PRESS_STATUS_REFUSED;
}

const char *press_full_message(void) {
    return "Too many presses are still open. Wait a moment and try again.";
}
