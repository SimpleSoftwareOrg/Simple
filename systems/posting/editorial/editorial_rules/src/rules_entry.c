#include <string.h>

#include "systems/posting/editorial/editorial_rules/src/rules_internal.h"

static const char ENTRY_LATIN[] = "entry";
static const char ENTRY_CYRILLIC[] = "\xd0\xb2\xd1\x85\xd0\xbe\xd0\xb4";

typedef struct free_phrase {
    const char *first;
    const char *second;
} free_phrase;

static const free_phrase FREE_PHRASES[] = {
    {"free", ENTRY_LATIN},
    {ENTRY_CYRILLIC, "\xd1\x81\xd0\xb2\xd0\xbe\xd0\xb1\xd0\xbe\xd0\xb4\xd0\xb5\xd0\xbd"},
    {"\xd0\xb1\xd0\xb5\xd0\xb7\xd0\xbf\xd0\xbb\xd0\xb0\xd1\x82\xd0\xb5\xd0\xbd", ENTRY_CYRILLIC},
};

static bool word_at(rules_span text, size_t offset, const char *word, size_t *out_end) {
    rules_span seq = {.bytes = (const uint8_t *)word, .length = strlen(word)};
    return rules_match_folded(text, offset, seq, out_end);
}

static bool phrase_at(rules_span text, size_t offset, const free_phrase *phrase, size_t *out_end) {
    size_t first_end = 0;
    size_t second_start = 0;
    if (!word_at(text, offset, phrase->first, &first_end)) {
        return false;
    }
    second_start = rules_skip_spaces(text, first_end);
    if (second_start == first_end || !word_at(text, second_start, phrase->second, out_end)) {
        return false;
    }
    return rules_price_ends_word(text, *out_end);
}

bool rules_free_entry_at(rules_span text, size_t offset, rules_match_pos *pos) {
    if (!rules_price_starts_word(text, offset)) {
        return false;
    }
    for (size_t index = 0; index < sizeof FREE_PHRASES / sizeof FREE_PHRASES[0]; index++) {
        size_t end_off = 0;
        if (phrase_at(text, offset, &FREE_PHRASES[index], &end_off)) {
            *pos = (rules_match_pos){rules_size_to_u32(offset), rules_size_to_u32(end_off - offset), 0};
            return true;
        }
    }
    return false;
}

static bool is_digit_at(rules_span text, size_t offset) {
    return offset < text.length && text.bytes[offset] >= '0' && text.bytes[offset] <= '9';
}

static size_t number_on_line_end(rules_span text, size_t offset) {
    size_t cursor = offset;
    while (cursor < text.length && !is_digit_at(text, cursor) && text.bytes[cursor] != '\r' &&
           text.bytes[cursor] != '\n') {
        cursor += 1u;
    }
    if (!is_digit_at(text, cursor)) {
        return 0;
    }
    while (is_digit_at(text, cursor)) {
        cursor += 1u;
    }
    return cursor;
}

static size_t label_end(rules_span text, size_t label_start) {
    size_t word_end = 0;
    size_t colon = 0;
    if (!word_at(text, label_start, ENTRY_LATIN, &word_end) &&
        !word_at(text, label_start, ENTRY_CYRILLIC, &word_end)) {
        return 0;
    }
    colon = rules_skip_spaces(text, word_end);
    if (colon >= text.length || text.bytes[colon] != ':') {
        return 0;
    }
    return colon + 1u;
}

bool rules_entry_line_at(rules_span text, size_t offset, rules_match_pos *pos) {
    size_t label_start = 0;
    size_t after_colon = 0;
    size_t end_off = 0;
    if (offset > 0 && text.bytes[offset - 1u] != '\n') {
        return false;
    }
    label_start = rules_skip_spaces(text, offset);
    after_colon = label_end(text, label_start);
    if (after_colon == 0) {
        return false;
    }
    end_off = number_on_line_end(text, after_colon);
    if (end_off == 0) {
        return false;
    }
    *pos = (rules_match_pos){rules_size_to_u32(label_start), rules_size_to_u32(end_off - label_start), 0};
    return true;
}
