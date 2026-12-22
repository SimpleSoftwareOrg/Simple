#include "lib/fmt/deskplan/names/src/desknames_internal.h"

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
    {0x2010u, '-'},
    {0x2011u, '-'},
    {0x2012u, '-'},
    {0x2013u, '-'},
    {0x2014u, '-'},
    {0x2212u, '-'},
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

static uint32_t desknames_next(core_str_t text, size_t *pos) {
    if (*pos >= text.len) {
        return (uint32_t)DESKNAMES_END;
    }
    desknames_letter_t letter = desknames_letter(text, *pos);
    *pos += letter.len;
    while (letter.code == ' ' && *pos < text.len && text.ptr[*pos] == ' ') {
        *pos += 1u;
    }
    return desknames_fold(letter.code);
}

bool desknames_same(core_str_t left, core_str_t right) {
    size_t left_pos = 0;
    size_t right_pos = 0;
    uint32_t code = 0;
    while (code != (uint32_t)DESKNAMES_END) {
        code = desknames_next(left, &left_pos);
        if (code != desknames_next(right, &right_pos)) {
            return false;
        }
    }
    return true;
}
