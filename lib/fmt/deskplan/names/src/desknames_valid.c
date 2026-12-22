#include "lib/fmt/deskplan/names/src/desknames_internal.h"

typedef enum desknames_script {
    DESKNAMES_SCRIPT_NONE = 0,
    DESKNAMES_SCRIPT_LATIN,
    DESKNAMES_SCRIPT_GREEK,
    DESKNAMES_SCRIPT_CYRILLIC,
    DESKNAMES_SCRIPT_ARMENIAN,
    DESKNAMES_SCRIPT_CHEROKEE
} desknames_script;

typedef struct desknames_alphabet_t {
    uint32_t first;
    uint32_t last;
    desknames_script script;
} desknames_alphabet_t;

typedef struct desknames_state_t {
    bool space;
    desknames_script script;
} desknames_state_t;

static const desknames_range_t desknames_refused[] = {
    {0x0000u, 0x001Fu},
    {'"', '"'},
    {0x007Fu, 0x00A0u},
    {0x0251u, 0x0251u},
    {0x0261u, 0x0261u},
    {0x0300u, 0x036Fu},
    {0x115Fu, 0x1160u},
    {0x1680u, 0x1680u},
    {0x17B4u, 0x17B5u},
    {0x1AB0u, 0x1AFFu},
    {0x1DC0u, 0x1DFFu},
    {0x2000u, 0x200Au},
    {0x202Fu, 0x202Fu},
    {0x205Fu, 0x205Fu},
    {0x20D0u, 0x20FFu},
    {0x24B6u, 0x24E9u},
    {0x3000u, 0x3000u},
    {0x3164u, 0x3164u},
    {0xFB00u, 0xFB06u},
    {0xFE00u, 0xFE0Fu},
    {0xFE20u, 0xFE2Fu},
    {0xFF21u, 0xFF3Au},
    {0xFF41u, 0xFF5Au},
    {0xFFA0u, 0xFFA0u},
    {0x1D400u, 0x1D7FFu},
    {0xE0100u, 0xE01EFu},
    {DESKNAMES_BROKEN, DESKNAMES_END},
};

static const desknames_alphabet_t desknames_alphabets[] = {
    {'A', 'Z', DESKNAMES_SCRIPT_LATIN},
    {'a', 'z', DESKNAMES_SCRIPT_LATIN},
    {0x00C0u, 0x00D6u, DESKNAMES_SCRIPT_LATIN},
    {0x00D8u, 0x00F6u, DESKNAMES_SCRIPT_LATIN},
    {0x00F8u, 0x02AFu, DESKNAMES_SCRIPT_LATIN},
    {0x0370u, 0x03FFu, DESKNAMES_SCRIPT_GREEK},
    {0x0400u, 0x052Fu, DESKNAMES_SCRIPT_CYRILLIC},
    {0x0530u, 0x058Fu, DESKNAMES_SCRIPT_ARMENIAN},
    {0x13A0u, 0x13FFu, DESKNAMES_SCRIPT_CHEROKEE},
    {0x1E00u, 0x1EFFu, DESKNAMES_SCRIPT_LATIN},
    {0x1F00u, 0x1FFFu, DESKNAMES_SCRIPT_GREEK},
    {0xAB70u, 0xABBFu, DESKNAMES_SCRIPT_CHEROKEE},
};

static desknames_script desknames_script_of(uint32_t code) {
    for (size_t idx = 0; idx < sizeof desknames_alphabets / sizeof desknames_alphabets[0]; idx++) {
        if (code >= desknames_alphabets[idx].first && code <= desknames_alphabets[idx].last) {
            return desknames_alphabets[idx].script;
        }
    }
    return DESKNAMES_SCRIPT_NONE;
}

static bool desknames_scripts_clash(desknames_script before, desknames_script here) {
    return before != DESKNAMES_SCRIPT_NONE && here != DESKNAMES_SCRIPT_NONE && before != here;
}

static bool desknames_step(core_str_t name, size_t pos, desknames_letter_t letter, desknames_state_t *state) {
    bool space = letter.code == ' ';
    desknames_script script = desknames_script_of(letter.code);
    size_t count = sizeof desknames_refused / sizeof desknames_refused[0];
    if (desknames_in_ranges(letter.code, desknames_refused, count) || desknames_is_hidden(name, pos, letter.len)) {
        return false;
    }
    if (space && (state->space || pos + 1u == name.len)) {
        return false;
    }
    if (desknames_scripts_clash(state->script, script)) {
        return false;
    }
    state->space = space;
    state->script = script;
    return true;
}

bool desknames_valid(core_str_t name, size_t *bad_at) {
    desknames_state_t state = {true, DESKNAMES_SCRIPT_NONE};
    *bad_at = 0;
    while (*bad_at < name.len) {
        desknames_letter_t letter = desknames_letter(name, *bad_at);
        if (!desknames_step(name, *bad_at, letter, &state)) {
            return false;
        }
        *bad_at += letter.len;
    }
    return name.len > 0;
}

bool desknames_mixes(core_str_t name) {
    desknames_script before = DESKNAMES_SCRIPT_NONE;
    size_t pos = 0;
    while (pos < name.len) {
        desknames_letter_t letter = desknames_letter(name, pos);
        desknames_script here = desknames_script_of(letter.code);
        if (desknames_scripts_clash(before, here)) {
            return true;
        }
        if (!desknames_is_hidden(name, pos, letter.len)) {
            before = here;
        }
        pos += letter.len;
    }
    return false;
}
