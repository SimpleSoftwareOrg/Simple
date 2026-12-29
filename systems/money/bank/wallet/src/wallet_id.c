#include <string.h>

#include "lib/base/core/parse.h"
#include "systems/money/bank/wallet/src/wallet_glue.h"

enum { UUID_TEXT = 36, HEX_TEXT = 32, DECIMAL_MAX_DIGITS = 19, NUMBER_BYTES = 8, DASHES = 4 };

static const uint8_t dash_at[DASHES] = {8, 13, 18, 23};
static const uint8_t text_at[BANK_ID_BYTES] = {0, 2, 4, 6, 9, 11, 14, 16, 19, 21, 24, 26, 28, 30, 32, 34};
static const uint8_t hex_at[BANK_ID_BYTES] = {0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30};
static const char hex_digits[] = "0123456789abcdef";

static bool is_digit(char symbol) {
    return symbol >= '0' && symbol <= '9';
}

static bool dashes_in_place(const char *text) {
    for (size_t index = 0; index < DASHES; index++) {
        if (text[dash_at[index]] != '-') return false;
    }
    return true;
}

static bool id_from_pairs(const char *text, const uint8_t *place, uint8_t account[BANK_ID_BYTES]) {
    for (size_t index = 0; index < BANK_ID_BYTES; index++) {
        int high = core_parse_hex_nibble(text[place[index]]);
        int low = core_parse_hex_nibble(text[place[index] + 1u]);
        if (high < 0 || low < 0) return false;
        account[index] = ((high << 4) | low) & UINT8_MAX;
    }
    return true;
}

static bool id_from_uuid(const char *text, uint8_t account[BANK_ID_BYTES]) {
    return dashes_in_place(text) && id_from_pairs(text, text_at, account);
}

static bool id_from_hex(const char *text, uint8_t account[BANK_ID_BYTES]) {
    return id_from_pairs(text, hex_at, account);
}

static bool id_from_decimal(core_str_t text, uint8_t account[BANK_ID_BYTES]) {
    uint64_t value = 0;
    if (text.len > DECIMAL_MAX_DIGITS || text.ptr[0] == '0') return false;
    for (size_t index = 0; index < text.len; index++) {
        if (!is_digit(text.ptr[index])) return false;
        value = value * 10u + (uint64_t)(text.ptr[index] - '0');
    }
    memset(account, 0, BANK_ID_BYTES);
    for (size_t index = 0; index < NUMBER_BYTES; index++) account[index] = (value >> (8u * index)) & UINT8_MAX;
    return true;
}

bool wallet_id_from_text(core_str_t text, uint8_t account[BANK_ID_BYTES]) {
    uint8_t parsed[BANK_ID_BYTES];
    bool parsed_ok;
    if (text.ptr == NULL || text.len == 0 || account == NULL) return false;
    if (text.len == UUID_TEXT) parsed_ok = id_from_uuid(text.ptr, parsed);
    else if (text.len == HEX_TEXT) parsed_ok = id_from_hex(text.ptr, parsed);
    else parsed_ok = id_from_decimal(text, parsed);
    if (!parsed_ok) return false;
    memcpy(account, parsed, BANK_ID_BYTES);
    return true;
}

static size_t decimal_text(const uint8_t account[BANK_ID_BYTES], char digits[DECIMAL_MAX_DIGITS + 2]) {
    char reversed[DECIMAL_MAX_DIGITS + 2];
    uint64_t value = 0;
    size_t count = 0;
    for (size_t index = 0; index < NUMBER_BYTES; index++) value |= (uint64_t)account[index] << (8u * index);
    do {
        reversed[count++] = hex_digits[value % 10u];
        value /= 10u;
    } while (value != 0);
    for (size_t index = 0; index < count; index++) digits[index] = reversed[count - 1u - index];
    return count;
}

static size_t uuid_text(const uint8_t account[BANK_ID_BYTES], char *text) {
    for (size_t index = 0; index < DASHES; index++) text[dash_at[index]] = '-';
    for (size_t index = 0; index < BANK_ID_BYTES; index++) {
        text[text_at[index]] = hex_digits[account[index] >> 4];
        text[text_at[index] + 1u] = hex_digits[account[index] & 0x0Fu];
    }
    return UUID_TEXT;
}

size_t wallet_id_to_text(const uint8_t account[BANK_ID_BYTES], char *text, size_t cap) {
    char formed[UUID_TEXT + 1];
    size_t length;
    if (account == NULL || text == NULL) return 0;
    if (wallet_bytes_zero(account + NUMBER_BYTES, BANK_ID_BYTES - NUMBER_BYTES)) length = decimal_text(account, formed);
    else length = uuid_text(account, formed);
    if (length == 0 || cap < length) return 0;
    memcpy(text, formed, length);
    if (cap > length) text[length] = '\0';
    return length;
}
