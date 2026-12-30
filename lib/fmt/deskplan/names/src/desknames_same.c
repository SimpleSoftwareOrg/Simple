#include "lib/fmt/deskplan/names/src/desknames_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

typedef struct desknames_case_t {
    uint32_t first;
    uint32_t last;
    uint32_t every;
    uint32_t add;
} desknames_case_t;

typedef struct desknames_twin_t {
    uint32_t from;
    uint32_t into;
} desknames_twin_t;

static const desknames_case_t desknames_cases[] = {
    {'A', 'Z', 1u, 32u},
    {0x00C0u, 0x00D6u, 1u, 32u},
    {0x00D8u, 0x00DEu, 1u, 32u},
    {0x0100u, 0x012Eu, 2u, 1u},
    {0x0132u, 0x0136u, 2u, 1u},
    {0x0139u, 0x0147u, 2u, 1u},
    {0x014Au, 0x0176u, 2u, 1u},
    {0x0179u, 0x017Du, 2u, 1u},
    {0x01CDu, 0x01DBu, 2u, 1u},
    {0x01DEu, 0x01EEu, 2u, 1u},
    {0x01F8u, 0x021Eu, 2u, 1u},
    {0x0222u, 0x0232u, 2u, 1u},
    {0x0400u, 0x040Fu, 1u, 80u},
    {0x0410u, 0x042Fu, 1u, 32u},
    {0x0460u, 0x0480u, 2u, 1u},
    {0x048Au, 0x04BEu, 2u, 1u},
    {0x04C1u, 0x04CDu, 2u, 1u},
    {0x04D0u, 0x052Eu, 2u, 1u},
    {0x1E00u, 0x1E94u, 2u, 1u},
    {0x1EA0u, 0x1EFEu, 2u, 1u},
};

static const desknames_twin_t desknames_twins[] = {
    {0x0130u, 'i'},
    {0x0131u, 'i'},
    {0x0178u, 0x00FFu},
    {0x018Fu, 0x0259u},
    {0x1E9Eu, 0x00DFu},
    {0x0430u, 'a'},
    {0x0432u, 'b'},
    {0x0435u, 'e'},
    {0x043Au, 'k'},
    {0x043Cu, 'm'},
    {0x043Du, 'h'},
    {0x043Eu, 'o'},
    {0x0440u, 'p'},
    {0x0441u, 'c'},
    {0x0442u, 't'},
    {0x0443u, 'y'},
    {0x0445u, 'x'},
    {0x0455u, 's'},
    {0x0456u, 'i'},
    {0x0458u, 'j'},
    {0x04BBu, 'h'},
    {0x02BCu, '\''},
    {0x2018u, '\''},
    {0x2019u, '\''},
    {0x201Bu, '\''},
    {0x2032u, '\''},
    {0xFF07u, '\''},
    {0x0060u, '\''},
    {0x00B4u, '\''},
    {0x2010u, '-'},
    {0x2011u, '-'},
    {0x2012u, '-'},
    {0x2013u, '-'},
    {0x2014u, '-'},
    {0x2212u, '-'},
};

static const desknames_range_t desknames_spaces[] = {
    {0x0009u, 0x000Du},
    {' ', ' '},
    {0x00A0u, 0x00A0u},
    {0x1680u, 0x1680u},
    {0x2000u, 0x200Au},
    {0x202Fu, 0x202Fu},
    {0x205Fu, 0x205Fu},
    {0x3000u, 0x3000u},
};

static const desknames_range_t desknames_unseen[] = {
    {0x0000u, 0x0008u},
    {0x000Eu, 0x001Fu},
    {0x007Fu, 0x007Fu},
    {0x034Fu, 0x034Fu},
    {0x115Fu, 0x1160u},
    {0x17B4u, 0x17B5u},
    {0x180Bu, 0x180Fu},
    {0x3164u, 0x3164u},
    {0xFE00u, 0xFE0Fu},
    {0xFFA0u, 0xFFA0u},
    {0xE0100u, 0xE01EFu},
};

static uint32_t desknames_lower(uint32_t code) {
    for (size_t idx = 0; idx < sizeof desknames_cases / sizeof desknames_cases[0]; idx++) {
        const desknames_case_t *row = &desknames_cases[idx];
        if (code >= row->first && code <= row->last && (code - row->first) % row->every == 0u) {
            return code + row->add;
        }
    }
    return code;
}

static uint32_t desknames_fold(uint32_t code) {
    uint32_t lower = desknames_lower(code);
    for (size_t idx = 0; idx < sizeof desknames_twins / sizeof desknames_twins[0]; idx++) {
        if (desknames_twins[idx].from == lower) {
            return desknames_twins[idx].into;
        }
    }
    return lower;
}

static bool desknames_is_space(uint32_t code) {
    return desknames_in_ranges(code, desknames_spaces, sizeof desknames_spaces / sizeof desknames_spaces[0]);
}

static bool desknames_is_unseen(core_str_t text, size_t pos, desknames_letter_t letter) {
    size_t count = sizeof desknames_unseen / sizeof desknames_unseen[0];
    return desknames_in_ranges(letter.code, desknames_unseen, count) || desknames_is_hidden(text, pos, letter.len);
}

bool desknames_hides(core_str_t name) {
    size_t pos = 0;
    while (pos < name.len) {
        desknames_letter_t letter = desknames_letter(name, pos);
        bool line_space = letter.code != ' ' && letter.code < UTF8_ONE_BYTE_LIMIT && desknames_is_space(letter.code);
        if (line_space || desknames_is_unseen(name, pos, letter)) {
            return true;
        }
        pos += letter.len;
    }
    return false;
}

uint32_t desknames_next(desknames_reader_t *reader) {
    bool gap = false;
    while (reader->pos < reader->text.len) {
        desknames_letter_t letter = desknames_letter(reader->text, reader->pos);
        bool space = desknames_is_space(letter.code);
        if (!space && !desknames_is_unseen(reader->text, reader->pos, letter)) {
            if (gap && reader->started) {
                return ' ';
            }
            reader->started = true;
            reader->pos += letter.len;
            return desknames_fold(letter.code);
        }
        gap = gap || space;
        reader->pos += letter.len;
    }
    return (uint32_t)DESKNAMES_END;
}

bool desknames_same(core_str_t left, core_str_t right) {
    desknames_reader_t left_reader = {left, 0, false};
    desknames_reader_t right_reader = {right, 0, false};
    uint32_t code = 0;
    while (code != (uint32_t)DESKNAMES_END) {
        code = desknames_next(&left_reader);
        if (code != desknames_next(&right_reader)) {
            return false;
        }
    }
    return true;
}
