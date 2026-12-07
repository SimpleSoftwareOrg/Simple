#include <string.h>

#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz_call.h"

enum { CENT_DIGITS_MAX = 6, WHOLE_DIGITS_MOST = 13, U64_DIGITS_MOST = 20, UUID_TEXT = 36, NIBBLE_MASK = 15, ID = 16 };

typedef struct cents_case {
    const char *text;
    int64_t cents;
    bool ok;
} cents_case;

typedef struct number_case {
    const char *text;
    uint64_t value;
    bool ok;
} number_case;

typedef struct status_case {
    const char *text;
    uint8_t code;
} status_case;

static const cents_case cents_cases[] = {
    {"1e2", 0, false},           {"\"1.\"", 0, false},        {"\".5\"", 0, false},
    {"\"\"", 0, false},          {"\"-\"", 0, false},         {"\"+1\"", 0, false},
    {"\"1.5x\"", 0, false},      {"\"12a\"", 0, false},       {"\" 1\"", 0, false},
    {"\"--1\"", 0, false},       {"9999999999999.99", 999999999999999, true},
    {"10000000000000", 0, false}, {"0.005", 1, true},         {"\"0.0049999\"", 0, false},
    {"0.004999", 0, true},       {"-0.005", -1, true},        {"\"00000000000001.5\"", 0, false},
    {"true", 0, false},          {"{}", 0, false},            {"[1]", 0, false},
    {"100000.00", 10000000, true}, {"100000.01", 10000001, true}, {"-100000.00", -10000000, true},
    {"-100000.005", -10000001, true}, {"99999.995", 10000000, true}, {"20000000.00", 2000000000, true},
    {"20000000.01", 2000000001, true}, {"-20000000.00", -2000000000, true}, {"-20000000.005", -2000000001, true},
    {"\"0000000000003.10\"", 310, true}, {"\"-0\"", 0, true}, {"0.999995", 100, true},
    {"0.000001", 0, true},       {"1.000050", 100, true},     {"\"7.25 \"", 0, false},
    {"0.0049", 0, true},         {"0.0050", 1, true},         {"\"5.\"", 0, false},
    {"0.99", 99, true},          {"\"0.5\"", 50, true},       {"0.994999", 99, true}};

static const number_case number_cases[] = {
    {"0", 0, true}, {"1", 1, true}, {"255", 255, true}, {"256", 256, true}, {"65535", 65535, true},
    {"65536", 65536, true}, {"999", 999, true}, {"1000", 1000, true}, {"978", 978, true}, {"\"978\"", 978, true},
    {"977", 977, true}, {"979", 979, true}, {"4294967295", 4294967295u, true}, {"4294967296", 4294967296u, true},
    {"9223372036854775807", 9223372036854775807u, true}, {"9223372036854775808", 9223372036854775808u, true},
    {"18446744073709551615", 18446744073709551615u, true}, {"18446744073709551616", 0, false},
    {"99999999999999999999", 0, false}, {"\"000000000000000000001\"", 0, false},
    {"\"00000000000000000001\"", 1, true}, {"-1", 0, false}, {"1.0", 0, false}, {"1e3", 0, false},
    {"\"\"", 0, false}, {"\"12x\"", 0, false}, {"\"+1\"", 0, false}, {"true", 0, false},
    {"{\"a\":1}", 0, false}, {"[]", 0, false}, {"\"1 \"", 0, false}, {"16000001", 16000001, true},
    {"18446744073709551609", 18446744073709551609u, true}, {"18446744073709551610", 18446744073709551610u, true}};

static const status_case status_cases[] = {
    {"\"F\"", 1},  {"\"E\"", 2},  {"\"A\"", 3},  {"\"R\"", 4},  {"\"X\"", 5},       {"\"M\"", 6},  {"\"MA\"", 6},
    {"\"Mz\"", 6}, {"\"MZ\"", 6}, {"\"Ma\"", 6}, {"\"M1\"", 7}, {"\"M \"", 7},      {"\"M@\"", 7}, {"\"M[\"", 7},
    {"\"M`\"", 7}, {"\"M{\"", 7}, {"\"Q\"", 7},  {"\"f\"", 7},  {"\"FF\"", 7},      {"\"\\u0000\"", 7},
    {"\"MMM\"", 7}, {"\"@\"", 7}, {"\"\\u0046\"", 1}, {"\"G\"", 7}, {"\"Y\"", 7},  {"\"D\"", 7},  {"\"S\"", 7},
    {"\"B\"", 7},  {"\"Mm\"", 6}, {"\"MY\"", 6}, {"\"\"", 0},   {"1", 0},          {"null", 0},   {"[\"F\"]", 0}};

enum { STATUS_VALID = 30 };

static const uint64_t powers[] = {1u, 10u, 100u, 1000u, 10000u, 100000u, 1000000u, 10000000u};

static void put_digits(viva_fuzz_value *value, uint64_t number, uint32_t width) {
    char digits[24];
    uint64_t left = number;
    for (uint32_t place = 0; place < width; place++) {
        digits[width - 1u - place] = (char)('0' + left % 10u);
        left /= 10u;
    }
    viva_fuzz_value_bytes(value, digits, width);
}

static uint32_t digit_count(uint64_t number) {
    uint32_t count = 1;
    for (uint64_t left = number / 10u; left > 0; left /= 10u) count++;
    return count;
}

static uint64_t whole_of(viva_fuzz_bytes *bytes, uint8_t mode) {
    uint8_t size = (mode >> 3) & 3u;
    if (size == 0) return viva_fuzz_byte(bytes);
    if (size == 1) return viva_fuzz_u32(bytes) % 100000u + 99000u;
    if (size == 2) return viva_fuzz_u32(bytes);
    return viva_fuzz_u64(bytes) % 100000000000000u;
}

static int64_t rounded(uint64_t whole, uint64_t fraction, uint32_t digits) {
    uint64_t micro = fraction * powers[CENT_DIGITS_MAX - digits];
    uint64_t cents = whole * 100u + micro / 10000u;
    return (int64_t)(cents + ((micro % 10000u) >= 5000u ? 1u : 0u));
}

static void generated_cents(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_cents *expect, uint8_t mode) {
    bool negative = (mode & 0x20u) != 0, string = (mode & 0x40u) != 0;
    uint64_t whole = whole_of(bytes, mode);
    uint8_t shape = viva_fuzz_byte(bytes);
    uint32_t digits = shape % 8u, zeros = string ? (shape >> 3) % 4u : 0u;
    uint64_t fraction = digits == 0 ? 0 : viva_fuzz_u32(bytes) % powers[digits];
    if (string) viva_fuzz_value_put(value, "\"");
    if (negative) viva_fuzz_value_put(value, "-");
    put_digits(value, 0, zeros);
    put_digits(value, whole, digit_count(whole));
    if (digits > 0) viva_fuzz_value_put(value, ".");
    put_digits(value, fraction, digits);
    if (string) viva_fuzz_value_put(value, "\"");
    expect->ok = zeros + digit_count(whole) <= WHOLE_DIGITS_MOST && digits <= CENT_DIGITS_MAX;
    expect->cents = expect->ok ? rounded(whole, fraction, digits) : 0;
    if (negative) expect->cents = -expect->cents;
}

void viva_fuzz_cents_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_cents *expect) {
    uint8_t mode = viva_fuzz_mode(bytes);
    const cents_case *chosen;
    memset(expect, 0, sizeof *expect);
    if (mode < VIVA_FUZZ_WILD) {
        generated_cents(bytes, value, expect, mode);
        return;
    }
    if ((mode & 3u) == 0) {
        viva_fuzz_value_put(value, "null");
        expect->null = true;
        return;
    }
    chosen = &cents_cases[viva_fuzz_byte(bytes) % (sizeof cents_cases / sizeof cents_cases[0])];
    viva_fuzz_value_put(value, chosen->text);
    expect->ok = chosen->ok;
    expect->cents = chosen->cents;
}

static bool add_digit(uint64_t *number, uint32_t digit) {
    if (*number > (UINT64_MAX - digit) / 10u) return false;
    *number = *number * 10u + digit;
    return true;
}

static void generated_number(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_number *expect, bool string) {
    uint32_t count = 1u + viva_fuzz_byte(bytes) % (U64_DIGITS_MOST + 1u);
    uint64_t seed = viva_fuzz_u64(bytes) | 1u;
    expect->ok = count <= U64_DIGITS_MOST;
    if (string) viva_fuzz_value_put(value, "\"");
    for (uint32_t place = 0; place < count; place++) {
        uint32_t digit = place == 0 && !string ? 1u + (uint32_t)(seed % 9u) : (uint32_t)(seed % 10u);
        char symbol[1] = {(char)('0' + digit)};
        seed = seed / 10u + (seed % 7u) * 1000003u + 7u;
        viva_fuzz_value_bytes(value, symbol, 1);
        if (!add_digit(&expect->value, digit)) expect->ok = false;
    }
    if (string) viva_fuzz_value_put(value, "\"");
    if (!expect->ok) expect->value = 0;
}

void viva_fuzz_number_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_number *expect) {
    uint8_t mode = viva_fuzz_mode(bytes);
    const number_case *chosen;
    memset(expect, 0, sizeof *expect);
    if (mode < VIVA_FUZZ_WILD && (mode & 1u) != 0) {
        generated_number(bytes, value, expect, (mode & 0x40u) != 0);
        return;
    }
    if (mode < VIVA_FUZZ_WILD) {
        expect->value = viva_fuzz_byte(bytes);
        expect->ok = true;
        viva_fuzz_value_unsigned(value, expect->value);
        return;
    }
    if ((mode & 3u) == 0) {
        viva_fuzz_value_put(value, "null");
        expect->null = true;
        return;
    }
    chosen = &number_cases[viva_fuzz_byte(bytes) % (sizeof number_cases / sizeof number_cases[0])];
    viva_fuzz_value_put(value, chosen->text);
    expect->ok = chosen->ok;
    expect->value = chosen->value;
}

static void put_hex(viva_fuzz_value *value, uint8_t byte, uint32_t casing) {
    static const char lower[] = "0123456789abcdef";
    static const char upper[] = "0123456789ABCDEF";
    char pair[2] = {(casing & 1u) != 0 ? upper[byte >> 4] : lower[byte >> 4],
                    (casing & 2u) != 0 ? upper[byte & NIBBLE_MASK] : lower[byte & NIBBLE_MASK]};
    viva_fuzz_value_bytes(value, pair, 2);
}

static bool all_zero(const uint8_t *ident, size_t count) {
    for (size_t place = 0; place < count; place++) {
        if (ident[place] != 0) return false;
    }
    return true;
}

static void uuid_text(viva_fuzz_value *value, const uint8_t *ident, uint8_t casing) {
    for (uint32_t place = 0; place < ID; place++) {
        if (place == 4u || place == 6u || place == 8u || place == 10u) viva_fuzz_value_put(value, "-");
        put_hex(value, ident[place], (uint32_t)casing >> (place % 4u));
    }
}

static void salted_ident(viva_fuzz_bytes *bytes, uint8_t *ident) {
    for (uint32_t place = 0; place < ID; place++) {
        ident[place] = (uint8_t)(viva_fuzz_byte(bytes) ^ ((bytes->salt * 151u + place * 29u) >> 3));
    }
    ident[0] = (uint8_t)(ident[0] | 1u);
}

static bool spoil_uuid(viva_fuzz_value *value, uint8_t how, uint8_t where) {
    static const uint32_t dashes[4] = {8, 13, 18, 23};
    uint32_t place = where % UUID_TEXT;
    bool dash = place == 8u || place == 13u || place == 18u || place == 23u;
    if (how == 1u) value->text[1u + dashes[where % 4u]] = 'x';
    if (how == 2u) value->text[1u + place] = 'g';
    if (how == 3u) value->text[1u + place] = '-';
    if (how == 4u) {
        value->text[UUID_TEXT] = '"';
        value->len--;
    }
    if (how == 5u) {
        value->text[UUID_TEXT + 1u] = '0';
        viva_fuzz_value_put(value, "\"");
    }
    return how == 3u && dash;
}

void viva_fuzz_uuid_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value, viva_fuzz_ident *expect) {
    uint8_t mode = viva_fuzz_mode(bytes), casing = viva_fuzz_byte(bytes), how = mode & 7u;
    memset(expect, 0, sizeof *expect);
    if (mode >= VIVA_FUZZ_WILD && how >= 6u) {
        viva_fuzz_value_put(value, how == 6u ? "null" : "123456");
        expect->null = how == 6u;
        return;
    }
    if (mode >= VIVA_FUZZ_WILD && how == 0u) memset(expect->bytes, 0, sizeof expect->bytes);
    else salted_ident(bytes, expect->bytes);
    viva_fuzz_value_put(value, "\"");
    uuid_text(value, expect->bytes, casing);
    viva_fuzz_value_put(value, "\"");
    expect->ok = mode < VIVA_FUZZ_WILD || how == 0u;
    if (mode >= VIVA_FUZZ_WILD && how != 0u) expect->ok = spoil_uuid(value, how, viva_fuzz_byte(bytes));
    if (all_zero(expect->bytes, sizeof expect->bytes)) expect->ok = false;
}

uint8_t viva_fuzz_status_value(viva_fuzz_bytes *bytes, viva_fuzz_value *value) {
    uint8_t mode = viva_fuzz_mode(bytes);
    size_t count = mode < VIVA_FUZZ_WILD ? STATUS_VALID : sizeof status_cases / sizeof status_cases[0];
    const status_case *chosen = &status_cases[viva_fuzz_byte(bytes) % count];
    viva_fuzz_value_put(value, chosen->text);
    return chosen->code;
}
