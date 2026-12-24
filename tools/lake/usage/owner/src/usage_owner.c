#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/usage/owner/usage_owner.h"

static bool text_fits(core_str_t text, size_t most) {
    size_t index;
    if (text.len == 0 || text.len > most) return false;
    for (index = 0; index < text.len; index++) {
        if (text.ptr[index] < 0x20 || text.ptr[index] > 0x7e) return false;
    }
    return true;
}

static bool take_text(core_str_t *rest, char *text, size_t most) {
    static const core_str_t tab = {"\t", 1};
    core_str_t line = *rest;
    core_str_t field;
    if (!core_str_split_once(line, tab, &field, rest) || !text_fits(field, most)) return false;
    memcpy(text, field.ptr, field.len);
    text[field.len] = '\0';
    return true;
}

static usage_owners_rc add_line(usage_owners *owners, core_str_t line) {
    usage_owner *owner;
    if (owners->count >= USAGE_OWNERS) return USAGE_OWNERS_FULL;
    owner = &owners->rows[owners->count];
    if (!take_text(&line, owner->session, USAGE_TEXT_BYTES)) return USAGE_OWNERS_MALFORMED;
    if (!take_text(&line, owner->account, USAGE_ACCOUNT_BYTES)) return USAGE_OWNERS_MALFORMED;
    if (!text_fits(line, USAGE_TEXT_BYTES)) return USAGE_OWNERS_MALFORMED;
    if (owners->count > 0 && strcmp(owner[-1].session, owner->session) >= 0) return USAGE_OWNERS_UNSORTED;
    owners->count++;
    return USAGE_OWNERS_OK;
}

usage_owners_rc usage_owners_read(usage_owners *owners, core_str_t text) {
    static const core_str_t end = {"\n", 1};
    usage_owners_rc result = USAGE_OWNERS_OK;
    owners->count = 0;
    owners->line = 0;
    while (result == USAGE_OWNERS_OK && text.len > 0) {
        core_str_t line;
        core_str_t rest;
        bool whole = core_str_split_once(text, end, &line, &rest);
        owners->line++;
        result = whole ? add_line(owners, line) : USAGE_OWNERS_MALFORMED;
        text = rest;
    }
    if (result != USAGE_OWNERS_OK) owners->count = 0;
    return result;
}

const char *usage_owner_of(const usage_owners *owners, const char *session) {
    uint32_t low = 0;
    uint32_t high = owners->count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        int order = strcmp(owners->rows[middle].session, session);
        if (order == 0) return owners->rows[middle].account;
        if (order < 0) low = middle + 1;
        if (order > 0) high = middle;
    }
    return NULL;
}

const char *usage_account_of(const usage_owners *owners, const usage_answer *answer) {
    const char *owner;
    if (answer->account[0] != '\0') return answer->account;
    owner = usage_owner_of(owners, answer->session);
    return owner == NULL ? "" : owner;
}
