#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "systems/factory_crew/work/accounts/src/accounts_glue.h"

enum { BYTE_BITS = 8, HEX_BASE = 16 };

enum { ADD_VENDOR = 0, ADD_BASIS, ADD_OWN_WORK, ADD_BYTES };

enum { RULE_VENDOR = 0, RULE_OWN_PROGRAM, RULE_LOGIN, RULE_CHANGE, RULE_PUBLIC_CODE, RULE_BYTES };

static uint8_t byte_of(uint64_t value, uint32_t place) {
    return value >> (place * BYTE_BITS) & UINT8_MAX;
}

static bool has_more(uint64_t value, uint32_t bytes) {
    return value >> (bytes * BYTE_BITS) != 0;
}

static crew_account_added new_account(const accounts_turn *turn, const crew_asked *asked) {
    return (crew_account_added){.account = turn->head->seq, .person = asked->person, .login = asked->about,
                                .login_version = core_at_most_u32(asked->second, UINT32_MAX),
                                .goal_milli = ACCOUNTS_GOAL_AT_START, .reserve_milli = ACCOUNTS_RESERVE_AT_START,
                                .runs_at_once = ACCOUNTS_RUNS_AT_START, .name_bytes = asked->text_bytes,
                                .vendor = byte_of(asked->value, ADD_VENDOR), .basis = byte_of(asked->value, ADD_BASIS),
                                .own_work = byte_of(asked->value, ADD_OWN_WORK), .name_seal = asked->text_seal};
}

static bool is_good_account(const crew_asked *asked, const crew_account_added *added) {
    uint16_t name_most = asked->text_seal == CREW_PLAIN_TEXT ? CREW_NAME_MOST : CREW_NAME_HELD_MOST;
    if (asked->second > UINT32_MAX || has_more(asked->value, ADD_BYTES)) return false;
    if (added->vendor == 0 || added->vendor > CREW_VENDOR_MOST || added->own_work > 1) return false;
    if (added->basis != CREW_BY_PLAN && added->basis != CREW_BY_KEY) return false;
    return asked->text_bytes > 0 && asked->text_bytes <= name_most;
}

static uint8_t login_refusal(const accounts_book *book, const crew_account_added *added) {
    for (uint32_t index = 0; index < ACCOUNTS_MOST; index++) {
        const accounts_row *row = &book->rows[index];
        if (row->number == 0 || row->login == 0 || row->login != added->login) continue;
        if (row->person != added->person) return CREW_NOT_YOURS;
        if (row->is_closed == 0) return CREW_BAD_VALUE;
    }
    return 0;
}

static uint8_t vendor_refusal(const accounts_book *book, const crew_account_added *added) {
    const crew_vendor_rule *rule = accounts_rule(book, added->vendor);
    if (accounts_owns_factory(book, added->person)) return 0;
    if (rule == NULL || rule->login_on_server == CREW_NOT_KNOWN) return CREW_VENDOR_NOT_KNOWN;
    return rule->login_on_server == CREW_YES ? 0 : CREW_VENDOR_FORBIDS;
}

static uint8_t add_refusal(const accounts_turn *turn, const crew_asked *asked, const crew_account_added *added) {
    uint8_t refusal;
    if (asked->caller != CREW_CALLER_PERSON) return CREW_NOT_AGREED;
    if (!is_good_account(asked, added)) return CREW_BAD_VALUE;
    refusal = vendor_refusal(turn->before, added);
    if (refusal == 0) refusal = login_refusal(turn->before, added);
    return refusal == 0 && accounts_row_place(turn->after) == NULL ? CREW_FULL : refusal;
}

uint8_t accounts_add(const accounts_turn *turn, const accounts_request *request) {
    crew_account_added added = new_account(turn, request->asked);
    uint8_t refusal = add_refusal(turn, request->asked, &added);
    unsigned char *name;
    if (refusal != 0) return refusal;
    name = accounts_emit_added(turn->out, &added, added.name_bytes);
    if (name == NULL) return CREW_FULL;
    memcpy(name, request->text.bytes, added.name_bytes);
    ev_commit(turn->out);
    accounts_book_on_added(turn->after, turn->head, &added, request->text);
    return CREW_DONE;
}

static bool read_digest(ev_bytes text, uint8_t *digest) {
    if (text.len != CORE_HEX_SIGNS_OF_BYTE * CREW_DIGEST_BYTES) return false;
    for (uint32_t index = 0; index < CREW_DIGEST_BYTES; index++) {
        int32_t high = core_parse_hex_nibble((char)text.bytes[CORE_HEX_SIGNS_OF_BYTE * index]);
        int32_t low = core_parse_hex_nibble((char)text.bytes[CORE_HEX_SIGNS_OF_BYTE * index + 1]);
        if (high < 0 || low < 0) return false;
        digest[index] = core_at_most_u8((uint32_t)(high * HEX_BASE + low), UINT8_MAX);
    }
    return true;
}

static bool is_good_rule(const crew_vendor_rule *rule) {
    bool is_named = rule->vendor != 0 && rule->vendor <= CREW_VENDOR_MOST;
    bool is_answered = rule->own_program_only <= CREW_NO && rule->login_on_server <= CREW_NO;
    return is_named && is_answered && rule->account_change <= CREW_CHANGE_BY_ITSELF && rule->public_code <= CREW_NO;
}

uint8_t accounts_set_rule(const accounts_turn *turn, const accounts_request *request) {
    const crew_asked *asked = request->asked;
    crew_vendor_rule rule = {.read_us = (int64_t)asked->about, .person = asked->person,
                             .vendor = byte_of(asked->value, RULE_VENDOR),
                             .own_program_only = byte_of(asked->value, RULE_OWN_PROGRAM),
                             .login_on_server = byte_of(asked->value, RULE_LOGIN),
                             .account_change = byte_of(asked->value, RULE_CHANGE),
                             .public_code = byte_of(asked->value, RULE_PUBLIC_CODE)};
    if (!accounts_owns_factory(turn->after, asked->person)) return CREW_NOT_YOURS;
    if (asked->caller != CREW_CALLER_PERSON) return CREW_NOT_AGREED;
    if (has_more(asked->value, RULE_BYTES) || !is_good_rule(&rule)) return CREW_BAD_VALUE;
    if (!read_digest(request->text, rule.page_digest)) return CREW_BAD_VALUE;
    if (accounts_rule_place(turn->after, rule.vendor) == NULL) return CREW_FULL;
    if (accounts_emit_ruled(turn->out, &rule)) accounts_book_on_ruled(turn->after, turn->head, &rule);
    return CREW_DONE;
}
