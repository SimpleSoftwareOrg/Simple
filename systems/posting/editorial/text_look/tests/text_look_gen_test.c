#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/text_look/text_look.h"

enum { TEXT_LOOK_GEN_COUNT = 2000, TEXT_LOOK_GEN_BUF = 512, TEXT_LOOK_GEN_PIECES = 12 };

static char text_look_gen_buf[TEXT_LOOK_GEN_BUF];
static text_look_out text_look_gen_out;

typedef struct text_look_piece {
    const char *text;
    uint8_t kind;
    uint8_t offers;
    uint8_t is_word_safe;
    uint8_t reserved[5];
} text_look_piece;

static const text_look_piece TEXT_LOOK_GEN_SET[TEXT_LOOK_GEN_PIECES] = {
    {"sound", TEXT_LOOK_NONE, 0u, 1u, {0}},
    {"\xD0\xBD\xD0\xBE\xD1\x89", TEXT_LOOK_NONE, 0u, 1u, {0}},
    {"20.12", TEXT_LOOK_NONE, 0u, 0u, {0}},
    {"22:00", TEXT_LOOK_NONE, 0u, 0u, {0}},
    {"Amber Beats", TEXT_LOOK_NONE, 0u, 1u, {0}},
    {"https://example.org/a", TEXT_LOOK_LINK, 1u, 1u, {0}},
    {"example.org", TEXT_LOOK_LINK, 1u, 1u, {0}},
    {"info@example.org", TEXT_LOOK_CONTACT, 1u, 1u, {0}},
    {"@amber_club", TEXT_LOOK_CONTACT, 1u, 1u, {0}},
    {"+00 000 000 000", TEXT_LOOK_CONTACT, 1u, 0u, {0}},
    {"velvet", TEXT_LOOK_WORD, 0u, 1u, {0}},
    {"20 EUR", TEXT_LOOK_NONE, 1u, 0u, {0}},
};

static uint64_t text_look_gen_next(uint64_t *seed) {
    uint64_t value = *seed + 0x9E3779B97F4A7C15ULL;
    *seed = value;
    value = (value ^ (value >> 30u)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27u)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31u);
}

static void text_look_gen_append(size_t *len, const char *piece) {
    size_t plen = strlen(piece);
    if (*len + plen >= TEXT_LOOK_GEN_BUF) return;
    memcpy(text_look_gen_buf + *len, piece, plen);
    *len += plen;
}

typedef struct text_look_gen_state {
    uint64_t seed;
    size_t len;
    uint32_t line_words[5];
    uint32_t line_offers[5];
    uint32_t expected[TEXT_LOOK_KINDS];
} text_look_gen_state;

static void text_look_gen_line(text_look_gen_state *state, size_t line_idx) {
    size_t count = 1u + (size_t)(text_look_gen_next(&state->seed) % 4u);
    for (size_t idx = 0u; idx < count; idx++) {
        size_t pick = (size_t)(text_look_gen_next(&state->seed) % TEXT_LOOK_GEN_PIECES);
        if (idx > 0u) text_look_gen_append(&state->len, " ");
        text_look_gen_append(&state->len, TEXT_LOOK_GEN_SET[pick].text);
        if (TEXT_LOOK_GEN_SET[pick].kind == TEXT_LOOK_WORD) state->line_words[line_idx] += 1u;
        else if (TEXT_LOOK_GEN_SET[pick].kind != TEXT_LOOK_NONE) state->expected[TEXT_LOOK_GEN_SET[pick].kind] += 1u;
        if (TEXT_LOOK_GEN_SET[pick].offers != 0u) state->line_offers[line_idx] = 1u;
    }
    if ((text_look_gen_next(&state->seed) % 4u) == 0u) {
        text_look_gen_append(&state->len, " \xE2\x80\x93 night");
        state->expected[TEXT_LOOK_DASH] += 1u;
    }
}

static uint32_t text_look_gen_slow_count(const char *hay, size_t hay_len, const char *needle) {
    size_t nlen = strlen(needle);
    uint32_t hits = 0u;
    for (size_t pos = 0u; pos + nlen <= hay_len; pos++) {
        if (memcmp(hay + pos, needle, nlen) == 0) hits += 1u;
    }
    return hits;
}

static void text_look_gen_check_slow(ctest_t *test, size_t len, const text_look_out *out) {
    uint32_t slow_links = text_look_gen_slow_count(text_look_gen_buf, len, "https://example.org/a");
    uint32_t slow_bare = text_look_gen_slow_count(text_look_gen_buf, len, "example.org");
    uint32_t slow_mail = text_look_gen_slow_count(text_look_gen_buf, len, "info@example.org");
    uint32_t slow_handle = text_look_gen_slow_count(text_look_gen_buf, len, "@amber_club");
    uint32_t slow_phone = text_look_gen_slow_count(text_look_gen_buf, len, "+00 000 000 000");
    uint32_t slow_dash = text_look_gen_slow_count(text_look_gen_buf, len, "\xE2\x80\x93");
    uint32_t slow_words = text_look_gen_slow_count(text_look_gen_buf, len, "velvet");
    CHECK_EQ_U64(test, out->counts[TEXT_LOOK_LINK], slow_bare - slow_mail);
    CHECK_EQ_U64(test, out->counts[TEXT_LOOK_CONTACT], slow_mail + slow_handle + slow_phone);
    CHECK_EQ_U64(test, out->counts[TEXT_LOOK_DASH], slow_dash);
    CHECK_EQ_U64(test, out->counts[TEXT_LOOK_WORD] + out->counts[TEXT_LOOK_WORD_OFFER], slow_words);
    CHECK(test, slow_links <= slow_bare);
}

static void text_look_gen_one(ctest_t *test, uint64_t *seed, const text_look_word_entry *words, size_t word_count) {
    text_look_gen_state state = {.seed = *seed};
    size_t lines = 1u + (size_t)(text_look_gen_next(&state.seed) % 5u);
    text_look_ask ask;
    for (size_t idx = 0u; idx < lines; idx++) {
        if (idx > 0u) text_look_gen_append(&state.len, "\n");
        text_look_gen_line(&state, idx);
    }
    *seed = state.seed;
    for (size_t idx = 0u; idx < lines; idx++) {
        bool near = state.line_offers[idx] != 0u || (idx + 1u < lines && state.line_offers[idx + 1u] != 0u);
        state.expected[near ? TEXT_LOOK_WORD_OFFER : TEXT_LOOK_WORD] += state.line_words[idx];
    }
    ask = (text_look_ask){
        .text = (core_str_t){text_look_gen_buf, state.len},
        .title = core_str_from_cstr("Amber Beats"),
        .words = words,
        .word_count = word_count,
    };
    text_look_find(&ask, &text_look_gen_out);
    CHECK_EQ_U64(test, text_look_gen_out.is_broken, 0u);
    for (size_t kind = 1u; kind < TEXT_LOOK_KINDS; kind++) {
        CHECK_EQ_U64(test, text_look_gen_out.counts[kind], state.expected[kind]);
    }
    text_look_gen_check_slow(test, state.len, &text_look_gen_out);
}

static void text_look_test_gen_2000(ctest_t *test) {
    text_look_word_entry words[2] = {
        {.bytes = "velvet", .length = 6u, .used = 1u},
        {.bytes = "amber", .length = 5u, .used = 1u},
    };
    uint64_t seed = 0x123456789ABCDEF0ULL;
    for (size_t idx = 0u; idx < TEXT_LOOK_GEN_COUNT; idx++) {
        text_look_gen_one(test, &seed, words, 2u);
    }
}

CTEST_SUITE(
    "text_look_gen",
    {"gen_2000", text_look_test_gen_2000}
)
