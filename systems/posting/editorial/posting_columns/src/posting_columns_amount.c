#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/posting_columns/src/posting_columns_internal.h"

enum {
    POSTING_COLUMNS_AMOUNT_TOKENS = 7,
    POSTING_COLUMNS_CYR_BYTES = 2,
    POSTING_COLUMNS_CYR_LEAD_A = 0xD0,
    POSTING_COLUMNS_CYR_LEAD_B = 0xD1,
    POSTING_COLUMNS_CYR_CAP_FIRST = 0x90,
    POSTING_COLUMNS_CYR_CAP_MID = 0x9F,
    POSTING_COLUMNS_CYR_CAP_NEXT = 0xA0,
    POSTING_COLUMNS_CYR_CAP_LAST = 0xAF,
    POSTING_COLUMNS_CYR_LOW_FIRST = 0x80,
    POSTING_COLUMNS_CYR_LOW_LAST = 0x8F,
    POSTING_COLUMNS_CYR_LOW_END = 0xBF,
    POSTING_COLUMNS_CYR_YO_CAP = 0x81,
    POSTING_COLUMNS_CYR_YO_LOW = 0x91,
    POSTING_COLUMNS_CYR_SHIFT = 0x20,
    POSTING_COLUMNS_AMOUNT_GAP_NONE = 0,
    POSTING_COLUMNS_AMOUNT_GAP_ONE = 1,
    POSTING_COLUMNS_AMOUNT_GAP_MANY = 2
};

typedef struct posting_columns_amount_token {
    const char *word;
    uint8_t is_word;
    uint8_t reserved[7];
} posting_columns_amount_token;

static const posting_columns_amount_token POSTING_COLUMNS_TOKENS[POSTING_COLUMNS_AMOUNT_TOKENS] = {
    {.word = "\xe2\x82\xac", .is_word = 0u},
    {.word = "\xd0\xbb\xd0\xb2", .is_word = 1u},
    {.word = "\xd0\xb5\xd0\xb2\xd1\x80\xd0\xbe", .is_word = 1u},
    {.word = "leva", .is_word = 1u},
    {.word = "euro", .is_word = 1u},
    {.word = "eur", .is_word = 1u},
    {.word = "bgn", .is_word = 1u},
};

static bool posting_columns_is_ascii_letter(unsigned char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
}

static bool posting_columns_is_cyrillic_pair(unsigned char lead, unsigned char tail) {
    if (lead == POSTING_COLUMNS_CYR_LEAD_A) {
        return (tail >= POSTING_COLUMNS_CYR_CAP_FIRST && tail <= POSTING_COLUMNS_CYR_LOW_END) ||
               tail == POSTING_COLUMNS_CYR_YO_CAP;
    }
    if (lead == POSTING_COLUMNS_CYR_LEAD_B) {
        return (tail >= POSTING_COLUMNS_CYR_LOW_FIRST && tail <= POSTING_COLUMNS_CYR_LOW_LAST) ||
               tail == POSTING_COLUMNS_CYR_YO_LOW;
    }
    return false;
}

static bool posting_columns_is_letter_at(core_str_t text, size_t pos) {
    if (pos >= text.len) {
        return false;
    }
    if (posting_columns_is_ascii_letter((unsigned char)text.ptr[pos])) {
        return true;
    }
    if (text.len - pos < POSTING_COLUMNS_CYR_BYTES) {
        return false;
    }
    return posting_columns_is_cyrillic_pair((unsigned char)text.ptr[pos],
                                            (unsigned char)text.ptr[pos + 1u]);
}

static bool posting_columns_is_letter_before(core_str_t text, size_t pos) {
    if (pos == 0u) {
        return false;
    }
    if (posting_columns_is_ascii_letter((unsigned char)text.ptr[pos - 1u])) {
        return true;
    }
    if (pos < POSTING_COLUMNS_CYR_BYTES) {
        return false;
    }
    return posting_columns_is_cyrillic_pair((unsigned char)text.ptr[pos - POSTING_COLUMNS_CYR_BYTES],
                                            (unsigned char)text.ptr[pos - 1u]);
}

static unsigned char posting_columns_lower_ascii(unsigned char byte) {
    static const unsigned char lower[] = "abcdefghijklmnopqrstuvwxyz";
    if (byte >= 'A' && byte <= 'Z') {
        return lower[byte - 'A'];
    }
    return byte;
}

static bool posting_columns_match_cyr_pair(unsigned char src_lead, unsigned char src_tail,
                                           unsigned char pat_lead, unsigned char pat_tail) {
    unsigned int low_lead = src_lead;
    unsigned int low_tail = src_tail;
    if (src_lead == POSTING_COLUMNS_CYR_LEAD_A && src_tail >= POSTING_COLUMNS_CYR_CAP_FIRST &&
        src_tail <= POSTING_COLUMNS_CYR_CAP_MID) {
        low_tail = (unsigned int)src_tail + POSTING_COLUMNS_CYR_SHIFT;
    } else if (src_lead == POSTING_COLUMNS_CYR_LEAD_A && src_tail >= POSTING_COLUMNS_CYR_CAP_NEXT &&
               src_tail <= POSTING_COLUMNS_CYR_CAP_LAST) {
        low_lead = POSTING_COLUMNS_CYR_LEAD_B;
        low_tail = (unsigned int)src_tail - POSTING_COLUMNS_CYR_SHIFT;
    }
    return low_lead == pat_lead && low_tail == pat_tail;
}

static bool posting_columns_is_cyr_lead(unsigned char byte) {
    return byte == POSTING_COLUMNS_CYR_LEAD_A || byte == POSTING_COLUMNS_CYR_LEAD_B;
}

static bool posting_columns_step_char(core_str_t text, size_t base, const char *word, size_t *idx) {
    unsigned char pat = (unsigned char)word[*idx];
    unsigned char src = (unsigned char)text.ptr[base + *idx];
    if (posting_columns_is_cyr_lead(pat)) {
        if (!posting_columns_match_cyr_pair(src, (unsigned char)text.ptr[base + *idx + 1u],
                                            pat, (unsigned char)word[*idx + 1u])) {
            return false;
        }
        *idx += POSTING_COLUMNS_CYR_BYTES;
        return true;
    }
    if (posting_columns_lower_ascii(src) != pat) {
        return false;
    }
    *idx += 1u;
    return true;
}

static bool posting_columns_match_token(core_str_t text, size_t pos, const char *word) {
    size_t need = strlen(word);
    size_t idx = 0u;
    if (pos > text.len || text.len - pos < need) {
        return false;
    }
    while (idx < need) {
        if (!posting_columns_step_char(text, pos, word, &idx)) {
            return false;
        }
    }
    return true;
}

static size_t posting_columns_currency_len(core_str_t text, size_t pos) {
    for (size_t idx = 0u; idx < POSTING_COLUMNS_AMOUNT_TOKENS; idx++) {
        const posting_columns_amount_token *entry = &POSTING_COLUMNS_TOKENS[idx];
        size_t len;
        if (!posting_columns_match_token(text, pos, entry->word)) {
            continue;
        }
        len = strlen(entry->word);
        if (entry->is_word != 0u &&
            (posting_columns_is_letter_before(text, pos) ||
             posting_columns_is_letter_at(text, pos + len))) {
            continue;
        }
        return len;
    }
    return 0u;
}

static bool posting_columns_mark_token(size_t cur_len, size_t *pos, uint8_t gaps[2]) {
    if (gaps[0] <= POSTING_COLUMNS_AMOUNT_GAP_ONE) {
        return true;
    }
    gaps[1] = POSTING_COLUMNS_AMOUNT_GAP_NONE;
    gaps[0] = POSTING_COLUMNS_AMOUNT_GAP_MANY;
    *pos += cur_len;
    return false;
}

static size_t posting_columns_gap_len(core_str_t text, size_t pos) {
    static const char hard_space[] = "\xC2\xA0";
    const core_str_t rest = {text.ptr + pos, text.len - pos};
    if (text.ptr[pos] == ' ' || text.ptr[pos] == '\n') {
        return 1u;
    }
    return core_str_starts_with(rest, core_str_from_cstr(hard_space)) ? sizeof hard_space - 1u : 0u;
}

static uint8_t posting_columns_next_gap(uint8_t gap) {
    if (gap == POSTING_COLUMNS_AMOUNT_GAP_NONE) {
        return POSTING_COLUMNS_AMOUNT_GAP_ONE;
    }
    return POSTING_COLUMNS_AMOUNT_GAP_MANY;
}

static bool posting_columns_step_digit(size_t *pos, uint8_t gaps[2]) {
    if (gaps[1] <= POSTING_COLUMNS_AMOUNT_GAP_ONE) {
        return true;
    }
    gaps[0] = POSTING_COLUMNS_AMOUNT_GAP_NONE;
    gaps[1] = POSTING_COLUMNS_AMOUNT_GAP_MANY;
    *pos += 1u;
    return false;
}

static void posting_columns_step_non_token(core_str_t text, size_t *pos, uint8_t gaps[2]) {
    size_t gap_len = posting_columns_gap_len(text, *pos);
    if (gap_len > 0u) {
        gaps[0] = posting_columns_next_gap(gaps[0]);
        gaps[1] = posting_columns_next_gap(gaps[1]);
        *pos += gap_len;
        return;
    }
    gaps[0] = POSTING_COLUMNS_AMOUNT_GAP_MANY;
    gaps[1] = POSTING_COLUMNS_AMOUNT_GAP_MANY;
    *pos += 1u;
}

static bool posting_columns_step_amount(core_str_t text, size_t *pos, uint8_t gaps[2]) {
    unsigned char byte = (unsigned char)text.ptr[*pos];
    size_t cur_len;
    if (byte >= '0' && byte <= '9') {
        return posting_columns_step_digit(pos, gaps);
    }
    cur_len = posting_columns_currency_len(text, *pos);
    if (cur_len > 0u) {
        return posting_columns_mark_token(cur_len, pos, gaps);
    }
    posting_columns_step_non_token(text, pos, gaps);
    return false;
}

bool posting_columns_names_amount(core_str_t text) {
    uint8_t gaps[2] = {POSTING_COLUMNS_AMOUNT_GAP_MANY, POSTING_COLUMNS_AMOUNT_GAP_MANY};
    size_t pos = 0u;
    if (text.ptr == NULL) {
        return false;
    }
    while (pos < text.len) {
        if (posting_columns_step_amount(text, &pos, gaps)) {
            return true;
        }
    }
    return false;
}
