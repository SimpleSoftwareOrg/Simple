#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_rules/text_rules.h"

enum { TEXT_RULES_GEN_COUNT = 20000, TEXT_RULES_GEN_BUF = 256, TEXT_RULES_GEN_PIECES = 12 };

typedef struct text_rules_gen_rng {
    uint64_t state;
} text_rules_gen_rng;

typedef struct text_rules_gen_box {
    const char *const *items;
    size_t count;
} text_rules_gen_box;

static uint32_t text_rules_gen_next(text_rules_gen_rng *rng) {
    uint64_t value = rng->state + 0x9E3779B97F4A7C15ULL;
    rng->state = value;
    value = (value ^ (value >> 30u)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27u)) * 0x94D049BB133111EBULL;
    return (uint32_t)((value ^ (value >> 31u)) >> 32u);
}

static bool text_rules_gen_get_term(const void *context, size_t slot, text_rules_span *out) {
    const text_rules_gen_box *box = context;
    if (box == NULL || slot >= box->count) {
        return false;
    }
    out->bytes = (const uint8_t *)box->items[slot];
    out->length = strlen(box->items[slot]);
    return true;
}

typedef struct text_rules_gen_tokens {
    const char *const *items;
    size_t count;
} text_rules_gen_tokens;

static bool text_rules_gen_match_any(text_rules_span raw, size_t pos, const text_rules_gen_tokens *tokens,
                                     size_t *width) {
    for (size_t idx = 0; idx < tokens->count; idx++) {
        size_t tok_len = strlen(tokens->items[idx]);
        if (pos + tok_len <= raw.length && memcmp(raw.bytes + pos, tokens->items[idx], tok_len) == 0) {
            *width = tok_len;
            return true;
        }
    }
    return false;
}

static bool text_rules_gen_is_unseen_at(const uint8_t *bytes, size_t len, size_t pos, size_t *width) {
    static const char *const unseen[] = {
        "\xC2\xAD", "\xE2\x80\x8B", "\xE2\x80\x8C", "\xE2\x80\x8D", "\xE2\x81\xA0", "\xEF\xBB\xBF"};
    text_rules_gen_tokens tokens = {unseen, sizeof unseen / sizeof unseen[0]};
    return text_rules_gen_match_any((text_rules_span){bytes, len}, pos, &tokens, width);
}

static bool text_rules_gen_is_space_at(const uint8_t *bytes, size_t len, size_t pos, size_t *width) {
    static const char *const spaces[] = {
        " ", "\t", "\xC2\xA0", "\xE2\x80\x89", "\xE2\x80\xAF"};
    text_rules_gen_tokens tokens = {spaces, sizeof spaces / sizeof spaces[0]};
    return text_rules_gen_match_any((text_rules_span){bytes, len}, pos, &tokens, width);
}

static bool text_rules_gen_is_word_byte(uint8_t byte) {
    if ((byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z')) {
        return true;
    }
    return (byte >= '0' && byte <= '9') || byte == '_' || byte >= 0x80u;
}

static bool text_rules_gen_plain_find(const uint8_t *buf, size_t len, const char *word) {
    size_t word_len = strlen(word);
    if (word_len == 0 || word_len > len) {
        return false;
    }
    for (size_t pos = 0; pos + word_len <= len; pos++) {
        bool left_ok = pos == 0 || !text_rules_gen_is_word_byte(buf[pos - 1u]);
        bool right_ok = pos + word_len == len || !text_rules_gen_is_word_byte(buf[pos + word_len]);
        if (left_ok && right_ok && memcmp(buf + pos, word, word_len) == 0) {
            return true;
        }
    }
    return false;
}

typedef struct text_rules_gen_out {
    uint8_t *buf;
    size_t len;
    bool prev_space;
    uint8_t reserved[7];
} text_rules_gen_out;

static size_t text_rules_gen_step_simple(const uint8_t *raw, size_t raw_len, size_t pos, text_rules_gen_out *out) {
    size_t width = 0;
    if (text_rules_gen_is_unseen_at(raw, raw_len, pos, &width)) {
        return width;
    }
    if (text_rules_gen_is_space_at(raw, raw_len, pos, &width)) {
        if (!out->prev_space) {
            out->buf[out->len] = ' ';
            out->len += 1u;
            out->prev_space = true;
        }
        return width;
    }
    out->buf[out->len] = raw[pos];
    out->len += 1u;
    out->prev_space = false;
    return 1u;
}

static size_t text_rules_gen_normalize(const uint8_t *raw, size_t raw_len, uint8_t *buf) {
    size_t pos = 0;
    text_rules_gen_out out = {.buf = buf};
    while (pos < raw_len) {
        pos += text_rules_gen_step_simple(raw, raw_len, pos, &out);
    }
    return out.len;
}

static bool text_rules_gen_has_raw_unseen_or_soft(const uint8_t *raw, size_t raw_len) {
    size_t pos = 0;
    while (pos < raw_len) {
        size_t width = 0;
        if (text_rules_gen_is_unseen_at(raw, raw_len, pos, &width)) {
            return true;
        }
        if (raw[pos] >= 0x80u || raw[pos] == '\n' || raw[pos] == '\r') {
            return true;
        }
        pos += 1u;
    }
    return false;
}

static size_t text_rules_gen_build(text_rules_gen_rng *rng, uint8_t *buf) {
    static const char *const pieces[] = {
        "vip", "free", "drinks", "club", "night", "20", "10", "EUR", "euro", "\xE2\x82\xAC", "$",
        "USD", "GBP", "\xC2\xA3", "dollar", "dollars", "\xD0\xB5\xD0\xB2\xD1\x80\xD0\xB0",
        "\xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80", "\xD0\xB4\xD0\xBE\xD0\xBB\xD0\xB0\xD1\x80\xD0\xB0",
        "lv.", "\xD0\xBB\xD0\xB2.", ".-", ",-", ".\xE2\x80\x93", ",\xE2\x80\x93",
        "Entry:", "22 h", "22 \xD1\x87.", "Dec", "December",
        "\xD0\xB4\xD0\xB5\xD0\xBA\xD0\xB5\xD0\xBC\xD0\xB2\xD1\x80\xD0\xB8",
        " ", "  ", "\t", "\xC2\xA0", "\xE2\x80\x89", "\xE2\x80\xAF",
        "\xE2\x80\x8B", "\xE2\x80\x8C", "\xE2\x80\x8D", "\xE2\x81\xA0", "\xEF\xBB\xBF", "\xC2\xAD",
        "\n", "\r\n", "\n\n"};
    size_t count = sizeof pieces / sizeof pieces[0];
    size_t len = 0;
    for (size_t step = 0; step < TEXT_RULES_GEN_PIECES; step++) {
        const char *piece = pieces[text_rules_gen_next(rng) % count];
        size_t piece_len = strlen(piece);
        if (len + piece_len < TEXT_RULES_GEN_BUF) {
            memcpy(buf + len, piece, piece_len);
            len += piece_len;
        }
    }
    return len;
}

typedef struct text_rules_gen_stats {
    uint64_t plain_mismatch;
    uint64_t missed_simple;
    uint64_t total_refused;
    uint64_t bad_price_span;
} text_rules_gen_stats;

static uint8_t text_rules_gen_raw[TEXT_RULES_GEN_BUF];
static uint8_t text_rules_gen_norm[TEXT_RULES_GEN_BUF];

static void text_rules_gen_check_price(text_rules_span raw, text_rules_gen_stats *stats) {
    text_rules_answer price;
    text_rules_scan_prices(raw, &price);
    if (price.allowed == 0u &&
        (price.match_offset > raw.length || price.match_len > raw.length - price.match_offset)) {
        stats->bad_price_span += 1u;
    }
}

static void text_rules_gen_one(const text_rules_terms *terms, text_rules_gen_rng *rng, text_rules_gen_stats *stats) {
    text_rules_answer answer;
    size_t raw_len = text_rules_gen_build(rng, text_rules_gen_raw);
    size_t norm_len = text_rules_gen_normalize(text_rules_gen_raw, raw_len, text_rules_gen_norm);
    bool simple_hit = text_rules_gen_plain_find(text_rules_gen_norm, norm_len, "vip") ||
                      text_rules_gen_plain_find(text_rules_gen_norm, norm_len, "free drinks");
    text_rules_scan_terms(terms, (text_rules_span){text_rules_gen_raw, raw_len}, &answer);
    if (answer.allowed == 0u) {
        stats->total_refused += 1u;
    }
    if (simple_hit && answer.allowed == 1u) {
        stats->missed_simple += 1u;
    }
    if (!text_rules_gen_has_raw_unseen_or_soft(text_rules_gen_raw, raw_len) && (answer.allowed == 0u) != simple_hit) {
        stats->plain_mismatch += 1u;
    }
    text_rules_gen_check_price((text_rules_span){text_rules_gen_raw, raw_len}, stats);
}

static void text_rules_gen_check_terms(ctest_t *test) {
    static const char *const list[] = {"vip", "free drinks"};
    text_rules_gen_box box = {list, sizeof list / sizeof list[0]};
    text_rules_terms terms = {.context = &box, .get = text_rules_gen_get_term, .count = box.count};
    text_rules_gen_rng rng = {.state = 0x123456789ABCDEF0ULL};
    text_rules_gen_stats stats = {0};
    for (size_t iter = 0; iter < TEXT_RULES_GEN_COUNT; iter++) {
        text_rules_gen_one(&terms, &rng, &stats);
    }
    CHECK(test, stats.total_refused > 1000u);
    CHECK_EQ_U64(test, stats.missed_simple, 0u);
    CHECK_EQ_U64(test, stats.plain_mismatch, 0u);
    CHECK_EQ_U64(test, stats.bad_price_span, 0u);
}

CTEST_SUITE("text_rules_gen",
            {"generated_20000_terms", text_rules_gen_check_terms})
