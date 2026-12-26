#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/str.h"
#include "lib/ds/guardfiles/guardfiles.h"

#define LIST_OF(text) {(text), sizeof(text) - 1, true}

enum { MOST = 4096, WAYS = 9, WITH_WORDS = 3, FIRST_TOML = 6, PIECES = 16, RAW = 128 };

static const char *const g_pieces[2][PIECES] = {
    {"one", "two", "\n", "\n", "\t", "\t", " ", "1", "2", "10", "=", " = ", "1\t2\tone\n", "1\t1\tone\n", "one = 3\n", "#"},
    {"a", "b", "c", " = [", "\"x\"", "\"y\", ", ",", "]\n", "\n", "[t]\n", "[[t]]\n", " = 1\n", "#", "{", "}", "a = [\"x\", \"y\"]\n"},
};

static const guardfiles_file g_lists[WAYS] = {
    LIST_OF("a\tlines_open\n"),
    LIST_OF("a\tlines_open numbers=1,2 words=3\n"),
    LIST_OF("a\tlines_shut words=2\n"),
    LIST_OF("a\tlines_shut words=3 looser=2:1,one\n"),
    LIST_OF("a\tnumbers_max\n"),
    LIST_OF("a\tnumbers_min\n"),
    LIST_OF("a\ttoml_lists a=open b=shut c=free t.a=open t.*=shut\n"),
    LIST_OF("a\ttoml_lists *=open t.*=open t.b=shut\n"),
    LIST_OF("a\tlines_open\na\tlines_shut\n"),
};

static const guardfiles_answer g_turned[] = {
    [GUARDFILES_EQUAL] = GUARDFILES_EQUAL,
    [GUARDFILES_STRICTER] = GUARDFILES_LOOSER,
    [GUARDFILES_NOT_KNOWN] = GUARDFILES_NOT_KNOWN,
};

static const guardfiles_file g_without_words = LIST_OF("a\tlines_shut words=3\n");

static guardfiles_space g_space;
static char g_text[2][MOST + 1];
static char g_doubled[2 * MOST + 4];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static guardfiles_answer judge(const guardfiles_file *list, guardfiles_file before, guardfiles_file after) {
    guardfiles_change change = {{"a", 1}, before, after};
    guardfiles_input input = {{"list", 4}, *list, &change, 1};
    guardfiles_answer answer = GUARDFILES_NOT_PROTECTED;
    guardfiles_answer worst = guardfiles_judge(&g_space, &input, &answer);
    require(worst == answer);
    return answer;
}

static guardfiles_file pieces_of(uint32_t which, const char *const *pieces, const uint8_t *data, size_t size) {
    guardfiles_file file = {.bytes = g_text[which], .there = true};
    for (size_t index = 0; index < size; index++) {
        const char *piece = pieces[data[index] % PIECES];
        for (size_t at = 0; piece[at] != '\0' && file.size < MOST; at++) g_text[which][file.size++] = piece[at];
    }
    g_text[which][file.size] = '\n';
    file.size++;
    return file;
}

static guardfiles_file text_of(uint32_t which, const uint8_t *data, size_t size) {
    guardfiles_file file = {.bytes = g_text[which], .there = true};
    for (size_t index = 0; index < size && index < MOST; index++) {
        memcpy(&g_text[which][index], &data[index], 1);
        file.size++;
    }
    g_text[which][file.size] = '\n';
    file.size++;
    return file;
}

static guardfiles_file turned_round(guardfiles_file file) {
    guardfiles_file other = {.bytes = g_doubled, .there = true};
    uint32_t end = file.size;
    while (end > 0) {
        uint32_t start = end - 1;
        while (start > 0 && file.bytes[start - 1] != '\n') start--;
        memcpy(g_doubled + other.size, file.bytes + start, end - start);
        other.size += end - start;
        end = start;
    }
    memcpy(g_doubled + other.size, "#\n\n", 3);
    other.size += 3;
    return other;
}

static bool turned(uint32_t way, guardfiles_answer there, guardfiles_answer back) {
    if (there == GUARDFILES_LOOSER) return true;
    if (way == WITH_WORDS && there == GUARDFILES_NOT_KNOWN) return back == GUARDFILES_LOOSER || back == GUARDFILES_NOT_KNOWN;
    return back == g_turned[there];
}

static void require_only_worse(guardfiles_file before, guardfiles_file after) {
    guardfiles_answer with = judge(&g_lists[WITH_WORDS], before, after);
    guardfiles_answer without = judge(&g_without_words, before, after);
    if (without == GUARDFILES_STRICTER) require(with >= GUARDFILES_STRICTER);
    else require(with == without || (without == GUARDFILES_LOOSER && with == GUARDFILES_NOT_KNOWN));
}

static void require_sound(uint32_t way, guardfiles_file before, guardfiles_file after) {
    const guardfiles_file *list = &g_lists[way];
    guardfiles_answer there = judge(list, before, after);
    guardfiles_answer back = judge(list, after, before);
    guardfiles_answer same = judge(list, before, before);
    require(there >= GUARDFILES_EQUAL && there <= GUARDFILES_NOT_KNOWN);
    require(!(there == GUARDFILES_STRICTER && back == GUARDFILES_STRICTER));
    require(turned(way, there, back));
    require(same == GUARDFILES_EQUAL || same == GUARDFILES_NOT_KNOWN);
    require(same == GUARDFILES_EQUAL || there == GUARDFILES_NOT_KNOWN);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t half;
    uint32_t way;
    guardfiles_file before;
    guardfiles_file after;
    if (size < 3) return 0;
    way = data[0] % WAYS;
    half = 2 + (size - 2) * data[1] / UINT8_MAX;
    if (data[0] < RAW) {
        before = text_of(0, data + 2, half - 2);
        after = text_of(1, data + half, size - half);
    } else {
        const char *const *pieces = g_pieces[way < FIRST_TOML ? 0 : 1];
        before = pieces_of(0, pieces, data + 2, half - 2);
        after = pieces_of(1, pieces, data + half, size - half);
    }
    require_sound(way, before, after);
    if (way == WITH_WORDS) require_only_worse(before, after);
    if (way < FIRST_TOML) require(judge(&g_lists[way], before, turned_round(before)) == judge(&g_lists[way], before, before));
    (void)judge(&before, after, before);
    return 0;
}
