#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"
#include "lib/ds/verbook/src/verbook_internal.h"
#include "lib/ds/verbook/verbook.h"

enum { STATES = VERBOOK_BARRED + 1, TEN = 10, HEX = 16 };

static const char *const state_words[STATES] = {"", "waiting ", "current ", "earlier ", "taken-back ", "remembered ", "barred "};
static const char *const freezer_words[VERBOOK_FREEZERS] = {" person", " factory", " unsteady-test"};

static void put_text(core_buf_t *into, const char *text) {
    core_buf_put_str(into, core_str_from_cstr(text));
}

static void put_number(core_buf_t *into, const char *before, uint64_t number) {
    put_text(into, before);
    core_buf_put_u64(into, number);
}

static void put_row(core_buf_t *into, const verbook_row *row) {
    put_text(into, state_words[row->state]);
    for (uint32_t index = 0; index < VERBOOK_DIGEST; index++) {
        core_buf_put_char(into, "0123456789abcdef"[row->digest.bytes[index] / HEX]);
        core_buf_put_char(into, "0123456789abcdef"[row->digest.bytes[index] % HEX]);
    }
    put_number(into, " ", row->number);
    put_number(into, " ", row->arrived_s);
    if (row->in_spite_of_person != 0) {
        put_number(into, " ", row->in_spite_of_person);
        put_text(into, " ");
        put_text(into, row->in_spite_of_reason);
    }
    put_text(into, "\n");
}

bool verbook_write(const verbook *book, core_buf_t *into) {
    put_text(into, "verbook 1\n");
    put_number(into, "last ", book->last);
    put_number(into, "\nhold ", book->hold.number);
    put_number(into, " ", book->hold.time_s);
    put_text(into, "\nfreeze");
    for (uint32_t index = 0; index < VERBOOK_FREEZERS; index++) {
        if ((book->freezers >> index & 1u) != 0) put_text(into, freezer_words[index]);
    }
    put_text(into, "\n");
    for (uint32_t place = 0; place < book->count; place++) put_row(into, &book->rows[place]);
    put_text(into, "end\n");
    return !core_buf_overflow(into);
}

static bool take_text(core_str_t *rest, const char *text) {
    core_str_t wanted = core_str_from_cstr(text);
    if (!core_str_starts_with(*rest, wanted)) return false;
    rest->ptr += wanted.len;
    rest->len -= wanted.len;
    return true;
}

static bool is_digit(char letter) {
    int nibble = core_parse_hex_nibble(letter);
    return nibble >= 0 && nibble < TEN;
}

static bool take_number(core_str_t *rest, const char *before, uint64_t *number) {
    core_str_t digits;
    if (!take_text(rest, before)) return false;
    digits = (core_str_t){rest->ptr, 0};
    while (digits.len < rest->len && is_digit(rest->ptr[digits.len])) digits.len++;
    if (!core_parse_u64(digits, number) || (digits.len > 1 && digits.ptr[0] == '0')) return false;
    rest->ptr += digits.len;
    rest->len -= digits.len;
    return true;
}

static bool take_digest(core_str_t *rest, verbook_digest *digest) {
    if (rest->len < sizeof digest->bytes * 2u) return false;
    for (uint32_t index = 0; index < VERBOOK_DIGEST * 2u; index++) {
        char letter = rest->ptr[index];
        int nibble = core_parse_hex_nibble(letter);
        uint8_t *byte = &digest->bytes[index / 2u];
        if (nibble < 0 || core_ascii_lower(letter) != letter) return false;
        *byte = (*byte * HEX + nibble) & UINT8_MAX;
    }
    rest->ptr += sizeof digest->bytes * 2u;
    rest->len -= sizeof digest->bytes * 2u;
    return true;
}

static bool take_in_spite_of(core_str_t *rest, verbook_row *row) {
    core_str_t reason;
    if (take_text(rest, "\n")) return true;
    if (!take_number(rest, " ", &row->in_spite_of_person) || row->in_spite_of_person == 0) return false;
    if (!take_text(rest, " ") || !core_str_split_once(*rest, core_str_from_cstr("\n"), &reason, rest)) return false;
    if (!verbook_is_reason(reason)) return false;
    memcpy(row->in_spite_of_reason, reason.ptr, reason.len);
    return true;
}

static bool take_row(core_str_t *rest, verbook_row *row) {
    for (verbook_state state = VERBOOK_WAITING; state <= VERBOOK_BARRED; state++) {
        if (!take_text(rest, state_words[state])) continue;
        row->state = state;
        return take_digest(rest, &row->digest) && take_number(rest, " ", &row->number) && take_number(rest, " ", &row->arrived_s)
            && take_in_spite_of(rest, row);
    }
    return false;
}

static bool take_head(core_str_t *rest, verbook *book) {
    if (!take_text(rest, "verbook 1\n") || !take_number(rest, "last ", &book->last)) return false;
    if (!take_number(rest, "\nhold ", &book->hold.number) || !take_number(rest, " ", &book->hold.time_s)) return false;
    if (!take_text(rest, "\nfreeze")) return false;
    for (uint32_t index = 0; index < VERBOOK_FREEZERS; index++) {
        if (take_text(rest, freezer_words[index])) book->freezers |= 1u << index;
    }
    return take_text(rest, "\n");
}

static bool take_book(core_str_t *rest, verbook *book) {
    if (!take_head(rest, book)) return false;
    while (!take_text(rest, "end\n")) {
        if (book->count == VERBOOK_ROWS || !take_row(rest, &book->rows[book->count])) return false;
        book->count++;
    }
    return rest->len == 0 && verbook_is_valid(book);
}

bool verbook_read(core_str_t text, verbook *book) {
    memset(book, 0, sizeof *book);
    if (take_book(&text, book)) return true;
    memset(book, 0, sizeof *book);
    return false;
}
