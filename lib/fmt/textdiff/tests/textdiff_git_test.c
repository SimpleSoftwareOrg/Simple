#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/str.h"
#include "lib/fmt/textdiff/git_pairs.h"
#include "lib/fmt/textdiff/tests/textdiff_kit.h"
#include "lib/fmt/textdiff/textdiff.h"

enum { PAIRS = 20, ROOM = 4096 };

typedef struct git_pair {
    uint64_t around;
    core_str_t old_text;
    core_str_t new_text;
    core_str_t patch;
} git_pair;

static char g_room[ROOM];

static bool take_number(core_str_t *head, uint64_t *value) {
    core_str_t word;
    (void)core_str_split_once(*head, core_str_from_cstr(" "), &word, head);
    return core_parse_u64(word, value);
}

static bool take_bytes(core_str_t *rest, uint64_t length, core_str_t *bytes) {
    if (length > rest->len) return false;
    *bytes = (core_str_t){.ptr = rest->ptr, .len = length};
    rest->ptr += length;
    rest->len -= length;
    return true;
}

static bool take_texts(core_str_t *rest, const uint64_t lengths[3], git_pair *pair) {
    core_str_t end;
    size_t names;
    if (!take_bytes(rest, lengths[0], &pair->old_text) || !take_bytes(rest, lengths[1], &pair->new_text)) return false;
    if (!take_bytes(rest, lengths[2], &pair->patch) || !take_bytes(rest, 1, &end)) return false;
    names = core_str_find(pair->patch, core_str_from_cstr("\n--- "));
    if (names == CORE_NPOS) return false;
    pair->patch.ptr += names + 1u;
    pair->patch.len -= names + 1u;
    return end.ptr[0] == '\n';
}

static bool take_pair(core_str_t *rest, git_pair *pair) {
    uint64_t lengths[3];
    core_str_t head;
    core_str_t word;
    if (!core_str_split_once(*rest, core_str_from_cstr("\n"), &head, rest)) return false;
    if (!core_str_split_once(head, core_str_from_cstr(" "), &word, &head) || !core_str_eq(word, core_str_from_cstr("pair"))) return false;
    if (!core_str_split_once(head, core_str_from_cstr(" "), &word, &head) || !take_number(&head, &pair->around)) return false;
    if (!take_number(&head, &lengths[0]) || !take_number(&head, &lengths[1]) || !take_number(&head, &lengths[2])) return false;
    return take_texts(rest, lengths, pair);
}

static uint32_t read_pairs(ctest_t *test, git_pair pairs[PAIRS]) {
    core_str_t rest = {.ptr = (const char *)textdiff_git_pairs, .len = textdiff_git_pairs_len};
    uint32_t count = 0;
    while (count < PAIRS && take_pair(&rest, &pairs[count])) count++;
    CHECK_EQ_U64(test, count, PAIRS);
    CHECK_EQ_U64(test, rest.len, 0);
    return count;
}

static git_pair g_pairs[PAIRS];

static void t_twenty_pairs_are_as_git_writes_them(ctest_t *test) {
    uint32_t count = read_pairs(test, g_pairs);
    for (uint32_t index = 0; index < count; index++) {
        const git_pair *pair = &g_pairs[index];
        textdiff_ask ask = textdiff_kit_ask(pair->old_text, pair->new_text);
        core_buf_t into;
        ask.around = pair->around & UINT32_MAX;
        (void)core_buf_init(&into, g_room, sizeof g_room);
        CHECK_EQ_U64(test, textdiff_kit_write(&ask, &into), TEXTDIFF_CHANGED);
        CHECK_EQ_MEM(test, g_room, core_buf_len(&into), pair->patch.ptr, pair->patch.len);
    }
}

static void t_the_patch_of_git_can_be_applied(ctest_t *test) {
    uint32_t count = read_pairs(test, g_pairs);
    for (uint32_t index = 0; index < count; index++) {
        const git_pair *pair = &g_pairs[index];
        core_buf_t into;
        (void)core_buf_init(&into, g_room, sizeof g_room);
        CHECK(test, textdiff_kit_apply(pair->old_text, pair->patch, &into));
        CHECK_EQ_MEM(test, g_room, core_buf_len(&into), pair->new_text.ptr, pair->new_text.len);
    }
}

CTEST_SUITE("textdiff_git", {"twenty_pairs_are_as_git_writes_them", t_twenty_pairs_are_as_git_writes_them},
            {"the_patch_of_git_can_be_applied", t_the_patch_of_git_can_be_applied})
