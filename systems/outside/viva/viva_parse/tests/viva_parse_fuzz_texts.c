#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz_call.h"

enum { DAY_SECONDS = 86400, TIME_ROOM = 48, LENGTHS = 14, PIECES = 6, IBAN_ROOM = 48, ID = 16, BAD_TIMES = 24 };

static const char *const bad_times[BAD_TIMES] = {
    "2023-02-29T10:00:00Z",       "2024-02-30T10:00:00Z",       "2024-13-01T10:00:00Z",
    "2024-00-10T10:00:00Z",       "2024-01-00T10:00:00Z",       "1969-12-31T23:59:59Z",
    "2200-01-01T00:00:00Z",       "2024/01/01T10:00:00Z",       "2024-01-01 10:00:00Z",
    "2024-01-01T24:00:00Z",       "2024-01-01T10:60:00Z",       "2024-01-01T10:00:60Z",
    "2024-01-01T10:00:00",        "2024-01-01T10:00:00z",       "2024-01-01T10:00:00+0200",
    "2024-01-01T10:00:00.Z",      "2024-01-01T10:00:00.12345678Z", "2024-01-01T10:00:00+24:00",
    "2024-01-01T10:00:00+02:60",  "2024-01-01T1:00:00Z",        "2024-01-01T10:00:00ZZ",
    "1970-01-01T00:00:00Z",       "1970-01-01T01:00:00+01:00",  "2024-01-01T10-00-00Z"};

static const size_t lengths[LENGTHS] = {0, 1, 5, 19, 20, 21, 22, 51, 52, 53, 54, 60, 70, 3};

static void put_two(char *out, uint32_t number) {
    out[0] = (char)('0' + number / 10u % 10u);
    out[1] = (char)('0' + number % 10u);
}

static int32_t day_of(viva_fuzz_bytes *bytes) {
    uint8_t pick = viva_fuzz_byte(bytes);
    uint32_t spread = viva_fuzz_u32(bytes);
    if ((pick & 7u) == 0) return BANK_DAY_MIN - 2 + (int32_t)(spread % 5u);
    if ((pick & 7u) == 1) return BANK_DAY_MAX - 2 + (int32_t)(spread % 5u);
    if ((pick & 7u) == 2) return (int32_t)(spread % 84006u);
    if ((pick & 7u) == 3) return (int32_t)(spread % 3u);
    return 19723 + (int32_t)(spread % 1100u);
}

static size_t clock_text(char *out, uint32_t second, uint32_t digits, uint32_t fraction) {
    size_t used = 9;
    put_two(out + 1, second / 3600u);
    out[0] = 'T';
    out[3] = ':';
    put_two(out + 4, second / 60u % 60u);
    out[6] = ':';
    put_two(out + 7, second % 60u);
    if (digits == 0) return used;
    out[used++] = '.';
    for (uint32_t place = 0; place < digits; place++) out[used++] = (char)('0' + (fraction >> place) % 10u);
    return used;
}

static size_t zone_text(viva_fuzz_bytes *bytes, char *out, int32_t *offset, bool *ok) {
    uint8_t pick = viva_fuzz_byte(bytes);
    uint32_t hours = (uint32_t)viva_fuzz_byte(bytes) % 25u, minutes = (uint32_t)viva_fuzz_byte(bytes) % 61u;
    *offset = 0;
    *ok = true;
    if ((pick & 3u) == 0) {
        out[0] = 'Z';
        return 1;
    }
    if (bytes->tame) hours %= 24u;
    if (bytes->tame) minutes %= 60u;
    out[0] = (pick & 4u) != 0 ? '-' : '+';
    put_two(out + 1, hours);
    out[3] = ':';
    put_two(out + 4, minutes);
    *ok = hours < 24u && minutes < 60u;
    *offset = (int32_t)(hours * 3600u + minutes * 60u) * ((pick & 4u) != 0 ? -1 : 1);
    return 6;
}

static void bad_time(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_time *expect, uint8_t mode) {
    const char *text = bad_times[viva_fuzz_byte(bytes) % BAD_TIMES];
    expect->ok = false;
    if ((mode & 1u) != 0) viva_fuzz_value_put(value, (mode & 2u) != 0 ? "null" : "1704103200");
    else viva_fuzz_value_string(bytes, value, text, strlen(text));
}

void viva_fuzz_time_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_time *expect) {
    char text[TIME_ROOM];
    uint8_t mode = viva_fuzz_mode(bytes);
    int32_t day = day_of(bytes), offset = 0;
    uint32_t second = viva_fuzz_u32(bytes) % DAY_SECONDS, digits = viva_fuzz_byte(bytes) % 9u;
    size_t used;
    bool zone_ok = true;
    memset(expect, 0, sizeof *expect);
    if (mode >= VIVA_FUZZ_WILD && (mode & 0x30u) == 0x30u) {
        bad_time(bytes, value, expect, mode);
        return;
    }
    if (bytes->tame && digits > 7u) digits = 7u;
    used = eutime_day_to_text(day, text, sizeof text);
    used += clock_text(text + used, second, digits, viva_fuzz_u32(bytes));
    used += zone_text(bytes, text + used, &offset, &zone_ok);
    expect->utc = (int64_t)day * DAY_SECONDS + second - offset;
    expect->ok = used >= 20u && digits <= 7u && zone_ok && expect->utc > 0;
    viva_fuzz_value_string(bytes, value, text, used);
}

static size_t text_piece(char *out, uint32_t choice) {
    static const char *const pieces[PIECES] = {"\xC3\xA9", "\xE2\x82\xAC", "\xF0\x9F\x98\x80", "\x7F", "\x01", "\x1F"};
    uint32_t kind = choice % 16u;
    if (kind < 8u) {
        out[0] = (char)('A' + (choice >> 4) % 26u);
        return 1;
    }
    if (kind == 8u) {
        out[0] = (char)((choice >> 4) % 32u);
        return 1;
    }
    if (kind == 9u) {
        out[0] = ' ';
        return 1;
    }
    memcpy(out, pieces[kind % PIECES], strlen(pieces[kind % PIECES]));
    return strlen(pieces[kind % PIECES]);
}

static void odd_text(viva_fuzz_value *value, viva_fuzz_text *expect, uint8_t mode) {
    if ((mode & 3u) == 0) {
        viva_fuzz_value_put(value, "null");
        expect->null = true;
    } else if ((mode & 3u) == 1u) {
        viva_fuzz_value_put(value, "12");
    } else if ((mode & 3u) == 2u) {
        value->overlong = true;
    } else {
        viva_fuzz_value_put(value, "[\"text\"]");
    }
}

void viva_fuzz_text_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_text *expect) {
    uint8_t mode = viva_fuzz_mode(bytes);
    size_t target = lengths[viva_fuzz_byte(bytes) % LENGTHS];
    uint32_t seed = viva_fuzz_u32(bytes) | 1u;
    memset(expect, 0, sizeof *expect);
    if (mode >= VIVA_FUZZ_WILD && (mode & 0x40u) != 0) {
        odd_text(value, expect, mode);
        return;
    }
    while (expect->len < target) {
        expect->len += text_piece(expect->bytes + expect->len, (mode & 0x20u) != 0 ? seed % 8u : seed);
        seed = seed * 1103515245u + 12345u;
    }
    expect->string = true;
    viva_fuzz_value_string(bytes, value, expect->bytes, expect->len);
}

size_t viva_fuzz_clean_text(const viva_fuzz_text *text, char *out, size_t cap, bool *cut) {
    size_t keep = text->len;
    memset(out, 0, cap);
    if (keep > cap) {
        keep = cap;
        while (keep > 0 && ((uint8_t)text->bytes[keep] & 0xC0u) == 0x80u) keep--;
    }
    for (size_t place = 0; place < keep; place++) {
        uint8_t byte = (uint8_t)text->bytes[place];
        out[place] = byte < 0x20u || byte == 0x7Fu ? ' ' : text->bytes[place];
    }
    *cut = keep < text->len;
    return keep;
}

static uint32_t mod97(const char *text, size_t len) {
    uint32_t remainder = 0;
    for (size_t place = 0; place < len; place++) {
        char symbol = text[(place + 4u) % len];
        if (symbol >= '0' && symbol <= '9') remainder = (remainder * 10u + (uint32_t)(symbol - '0')) % 97u;
        else remainder = (remainder * 100u + (uint32_t)(symbol - 'A') + 10u) % 97u;
    }
    return remainder;
}

static size_t iban_clean(viva_fuzz_bytes *bytes, char *clean, uint8_t mode) {
    uint32_t seed = viva_fuzz_u32(bytes) | 1u;
    size_t len = 15u + viva_fuzz_byte(bytes) % 21u;
    uint32_t check;
    if (bytes->tame && len > 34u) len = 34u;
    clean[0] = (char)('A' + seed % 26u);
    clean[1] = (char)('A' + (seed >> 5) % 26u);
    clean[2] = '0';
    clean[3] = '0';
    for (size_t place = 4; place < len; place++) {
        seed = seed * 1103515245u + 12345u;
        clean[place] = (seed >> 16) % 3u == 0 ? (char)('A' + (seed >> 8) % 26u) : (char)('0' + (seed >> 8) % 10u);
    }
    check = 98u - mod97(clean, len);
    if (mode >= VIVA_FUZZ_WILD && (mode & 7u) == 1u) check = check == 98u ? 97u : check + 1u;
    put_two(clean + 2, check);
    if (mode >= VIVA_FUZZ_WILD && (mode & 7u) == 2u) clean[4u + (seed % (len - 4u))] = '-';
    return len;
}

static void iban_raw(viva_fuzz_bytes *bytes, viva_fuzz_value *value, core_str_t clean, uint8_t mode) {
    char raw[IBAN_ROOM * 2];
    size_t used = 0;
    for (size_t place = 0; place < clean.len; place++) {
        bool lower = (mode & 0x10u) != 0 && clean.ptr[place] >= 'A' && clean.ptr[place] <= 'Z';
        if ((mode & 8u) != 0 && place > 0 && place % 4u == 0) raw[used++] = ' ';
        raw[used++] = lower ? (char)(clean.ptr[place] - 'A' + 'a') : clean.ptr[place];
    }
    for (uint32_t place = 0; (mode & 0x20u) != 0 && place < 20u + (mode & 0x40u) / 4u; place++) raw[used++] = ' ';
    viva_fuzz_value_string(bytes, value, raw, used);
}

void viva_fuzz_iban_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_iban *expect) {
    char clean[IBAN_ROOM];
    uint8_t mode = viva_fuzz_mode(bytes);
    size_t len, raw;
    memset(expect, 0, sizeof *expect);
    if (mode >= VIVA_FUZZ_WILD && (mode & 7u) == 7u) {
        viva_fuzz_value_put(value, (mode & 8u) != 0 ? "null" : "123456789012345");
        return;
    }
    len = iban_clean(bytes, clean, mode);
    iban_raw(bytes, value, (core_str_t){clean, len}, mode);
    raw = len + ((mode & 8u) != 0 ? (len - 1u) / 4u : 0u) + ((mode & 0x20u) != 0 ? 20u + (mode & 0x40u) / 4u : 0u);
    expect->ok = len <= BANK_IBAN_MAX && raw <= 64u && mod97(clean, len) == 1u && memchr(clean, '-', len) == NULL;
    if (len <= BANK_IBAN_MAX) memcpy(expect->clean, clean, len);
    expect->len = expect->ok ? (uint8_t)len : 0u;
}

static bool any_set(const uint8_t *ident) {
    for (uint32_t place = 0; place < ID; place++) {
        if (ident[place] != 0) return true;
    }
    return false;
}

static void hex_account(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_ident *expect, uint8_t mode) {
    static const char digits[] = "0123456789abcdefABCDEF";
    char text[ID * 2];
    bool zero = mode >= VIVA_FUZZ_WILD && (mode & 0x40u) != 0;
    for (uint32_t place = 0; place < ID; place++) {
        uint32_t low;
        expect->bytes[place] = zero ? 0 : (uint8_t)(viva_fuzz_byte(bytes) ^ (bytes->salt * 97u + place));
        low = expect->bytes[place] & 15u;
        text[2u * place] = digits[expect->bytes[place] >> 4];
        text[2u * place + 1u] = digits[low + ((mode & 0x10u) != 0 && low > 9u ? 6u : 0u)];
    }
    expect->ok = any_set(expect->bytes);
    if (mode >= VIVA_FUZZ_WILD && (mode & 0x20u) != 0) {
        text[viva_fuzz_byte(bytes) % (ID * 2u)] = 'g';
        expect->ok = false;
    }
    viva_fuzz_value_string(bytes, value, text, sizeof text);
}

static void decimal_account(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_ident *expect, uint8_t mode) {
    uint64_t number = (viva_fuzz_u64(bytes) ^ ((uint64_t)bytes->salt * 2654435761u)) % 10000000000000000000u;
    viva_fuzz_value text = {.len = 0, .overlong = false};
    if ((mode & 0x30u) == 0x30u) number = viva_fuzz_byte(bytes);
    viva_fuzz_value_unsigned(&text, number);
    expect->ok = number != 0;
    for (uint32_t place = 0; place < 8u; place++) expect->bytes[place] = (uint8_t)(number >> (8u * place));
    if (mode >= VIVA_FUZZ_WILD && (mode & 0x40u) != 0) {
        viva_fuzz_value_put(value, "\"0");
        viva_fuzz_value_bytes(value, text.text, text.len);
        viva_fuzz_value_put(value, (mode & 0x20u) != 0 ? "1234567890123456789\"" : "\"");
        expect->ok = false;
        return;
    }
    if ((mode & 8u) != 0) viva_fuzz_value_put(value, "\"");
    viva_fuzz_value_bytes(value, text.text, text.len);
    if ((mode & 8u) != 0) viva_fuzz_value_put(value, "\"");
}

void viva_fuzz_account_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_ident *expect) {
    static const char *const odd[4] = {"null", "-5", "1.5", "true"};
    uint8_t mode = viva_fuzz_mode(bytes);
    memset(expect, 0, sizeof *expect);
    if ((mode & 3u) == 0) {
        decimal_account(bytes, value, expect, mode);
    } else if ((mode & 3u) == 1u) {
        hex_account(bytes, value, expect, mode);
    } else if ((mode & 3u) == 2u || mode < VIVA_FUZZ_WILD) {
        viva_fuzz_uuid_value(bytes, value, expect);
        if (value->len != 6u || memcmp(value->text, "123456", 6) != 0) return;
        memset(expect->bytes, 0, sizeof expect->bytes);
        memcpy(expect->bytes, (const uint8_t[]){0x40, 0xE2, 0x01}, 3);
        expect->ok = true;
    } else {
        viva_fuzz_value_put(value, odd[(mode >> 2) % 4u]);
    }
}
