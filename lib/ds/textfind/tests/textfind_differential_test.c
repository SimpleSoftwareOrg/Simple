#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/textfind/textfind.h"
#include "systems/money/pos/items/src/items_part.h"

enum { LETTERS = 14, STRING_ROOM = 16, STRINGS = LETTERS + LETTERS * LETTERS + LETTERS * LETTERS * LETTERS };

typedef struct sample_text {
    char bytes[STRING_ROOM];
    uint32_t length;
} sample_text;

static const char *const g_letters[LETTERS] = {
    "a", "Z", "-", " ", "\xD0\xAF", "\xD1\x8F", "\xD0\x81", "\xD1\x91",
    "\xD0\xA0", "\xD1\x80", "\xD0\x87", "\xD1\x97", "\xD0\xB0", "\xC3\x89"};

static sample_text g_samples[STRINGS];
static sample_text g_folded[STRINGS];

static void sample_append(sample_text *sample, uint32_t letter) {
    size_t length = strlen(g_letters[letter]);
    memcpy(sample->bytes + sample->length, g_letters[letter], length);
    sample->length += (uint32_t)length;
}

static uint32_t samples_make(void) {
    uint32_t count = 0;
    for (uint32_t size = 1; size <= 3u; size++) {
        uint32_t combinations = size == 1u ? LETTERS : size == 2u ? LETTERS * LETTERS : LETTERS * LETTERS * LETTERS;
        for (uint32_t number = 0; number < combinations; number++) {
            uint32_t rest = number;
            memset(&g_samples[count], 0, sizeof g_samples[count]);
            for (uint32_t place = 0; place < size; place++) {
                sample_append(&g_samples[count], rest % LETTERS);
                rest /= LETTERS;
            }
            count++;
        }
    }
    return count;
}

static core_str_t sample_view(uint32_t index) {
    return (core_str_t){g_samples[index].bytes, g_samples[index].length};
}

static uint32_t disagreements_for_hay(uint32_t hay, uint32_t count) {
    uint32_t disagreements = 0;
    for (uint32_t needle = 0; needle < count; needle++) {
        bool expected = items_fold_contains(sample_view(hay), sample_view(needle));
        if (textfind_contains(sample_view(hay), sample_view(needle)) != expected) disagreements++;
    }
    return disagreements;
}

static uint32_t samples_fold(uint32_t count) {
    uint32_t folded = 0;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t written = 0;
        if (textfind_fold(sample_view(index), g_folded[index].bytes, STRING_ROOM, &written)) folded++;
        g_folded[index].length = written;
    }
    return folded;
}

static bool fold_agrees(uint32_t left, uint32_t right) {
    bool same = g_folded[left].length == g_folded[right].length &&
                memcmp(g_folded[left].bytes, g_folded[right].bytes, g_folded[left].length) == 0;
    return same == items_fold_equal(sample_view(left), sample_view(right));
}

static void t_contains_agrees_with_pos_on_every_short_string(ctest_t *test) {
    uint32_t count = samples_make();
    uint32_t disagreements = 0;
    uint32_t found = 0;
    CHECK_EQ_U64(test, count, 2954);
    for (uint32_t hay = 0; hay < count; hay++) disagreements += disagreements_for_hay(hay, count);
    for (uint32_t hay = 0; hay < count; hay++) found += textfind_contains(sample_view(hay), sample_view(hay)) ? 1u : 0u;
    CHECK_EQ_U64(test, disagreements, 0);
    CHECK_EQ_U64(test, found, count);
}

static void t_fold_agrees_with_pos_equality_on_every_short_string(ctest_t *test) {
    uint32_t count = samples_make();
    uint32_t disagreements = 0;
    uint32_t equal = 0;
    CHECK_EQ_U64(test, samples_fold(count), count);
    for (uint32_t left = 0; left < count; left++) {
        for (uint32_t right = 0; right < count; right++) {
            disagreements += fold_agrees(left, right) ? 0u : 1u;
            equal += items_fold_equal(sample_view(left), sample_view(right)) ? 1u : 0u;
        }
    }
    CHECK_EQ_U64(test, disagreements, 0);
    CHECK(test, equal > count);
}

CTEST_SUITE("textfind_differential",
    {"contains_agrees_with_pos_on_every_short_string", t_contains_agrees_with_pos_on_every_short_string},
    {"fold_agrees_with_pos_equality_on_every_short_string", t_fold_agrees_with_pos_equality_on_every_short_string})
