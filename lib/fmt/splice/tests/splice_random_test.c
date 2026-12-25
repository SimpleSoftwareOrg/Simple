#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/splice/tests/splice_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { PAIRS = 10000, SEED = 1123, SETS = 3, KINDS = 4, LETTERS = 5, WORD_MOST = 12, EDITS_MOST = 3, CHANGED_LEAST = 1000 };

typedef struct splice_word {
    size_t length;
    size_t letters[WORD_MOST + EDITS_MOST];
} splice_word;

typedef struct splice_set {
    size_t count;
    const char *letters[LETTERS];
} splice_set;

static const splice_set g_sets[SETS] = {
    {2, {"a", "b"}},
    {5, {"\xD0\xB4", "\xD0\xB5", "\xD1\x80", "\xD0\x80", "a"}},
    {4, {"\xD0", "\xB4", "\x80", "a"}},
};

static splice_word g_words[2];
static char g_texts[2][64];
static uint32_t g_seen[SETS][KINDS];

static void random_word(simrng_t *random, const splice_set *set, splice_word *word) {
    word->length = simrng_below(random, WORD_MOST + 1);
    for (size_t index = 0; index < word->length; index++) word->letters[index] = simrng_below(random, set->count);
}

static void add_letter(splice_word *word, size_t place, size_t letter) {
    memmove(&word->letters[place + 1], &word->letters[place], (word->length - place) * sizeof word->letters[0]);
    word->letters[place] = letter;
    word->length++;
}

static void drop_letter(splice_word *word, size_t place) {
    word->length--;
    memmove(&word->letters[place], &word->letters[place + 1], (word->length - place) * sizeof word->letters[0]);
}

static void edit_word(simrng_t *random, const splice_set *set, splice_word *word) {
    size_t edits = 1 + simrng_below(random, EDITS_MOST);
    for (size_t index = 0; index < edits; index++) {
        size_t letter = simrng_below(random, set->count);
        size_t place = simrng_below(random, word->length);
        uint64_t way = simrng_below(random, 3);
        if (way == 0 || word->length == 0) {
            add_letter(word, simrng_below(random, word->length + 1), letter);
        } else if (way == 1) {
            drop_letter(word, place);
        } else {
            word->letters[place] = letter;
        }
    }
}

static core_str_t write_word(const splice_set *set, size_t which) {
    const splice_word *word = &g_words[which];
    core_buf_t into;
    (void)core_buf_init(&into, g_texts[which], sizeof g_texts[which]);
    for (size_t index = 0; index < word->length; index++) {
        core_buf_put_str(&into, splice_kit_text(set->letters[word->letters[index]]));
    }
    return core_buf_str(&into);
}

static splice_kind check_pair(ctest_t *test, core_str_t before, core_str_t after) {
    splice_change change;
    core_str_t written;
    splice_kind kind = splice_of(before, after, &change);
    CHECK_EQ_I64(test, kind, splice_kit_kind(before, after));
    CHECK_EQ_I64(test, splice_kit_apply(before, &change, &written), SPLICE_APPLIED);
    CHECK_EQ_MEM(test, written.ptr, written.len, after.ptr, after.len);
    CHECK(test, splice_kit_is_smallest(before, after, &change));
    return splice_kit_kind(before, after);
}

static void apply_of_splice_gives_the_new_text(ctest_t *test) {
    simrng_t random;
    memset(g_seen, 0, sizeof g_seen);
    simrng_seed(&random, SEED);
    for (uint32_t index = 0; index < PAIRS; index++) {
        size_t which = simrng_below(&random, SETS);
        const splice_set *set = &g_sets[which];
        random_word(&random, set, &g_words[0]);
        if (index % 2 == 0) {
            random_word(&random, set, &g_words[1]);
        } else {
            g_words[1] = g_words[0];
            edit_word(&random, set, &g_words[1]);
        }
        g_seen[which][check_pair(test, write_word(set, 0), write_word(set, 1))]++;
    }
    for (size_t which = 0; which < SETS; which++) {
        CHECK(test, g_seen[which][SPLICE_CHANGED] >= CHANGED_LEAST);
        for (size_t kind = 0; kind < KINDS; kind++) CHECK(test, g_seen[which][kind] > 0);
    }
}

CTEST_SUITE("splice_random", {"apply_of_splice_gives_the_new_text", apply_of_splice_gives_the_new_text})
