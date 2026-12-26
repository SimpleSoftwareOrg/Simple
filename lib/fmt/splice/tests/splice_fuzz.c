#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/splice/tests/splice_kit.h"

enum { FUZZ_HEAD = 20, FUZZ_LETTERS = 1024, FUZZ_ROOM = 4096, FUZZ_SMALL = 64, FUZZ_BEHIND = 0x5A };

typedef struct fuzz_word {
    size_t length;
    uint8_t letters[FUZZ_LETTERS];
} fuzz_word;

static const char *const g_spelling[] = {
    "a", "b", "\xD0\xB4", "\xD0\xB5", "\xD1\x80", "\xD0\x80", "\xE2\x82\xAC", "\n",
};

static fuzz_word g_words[2];
static char g_texts[2][FUZZ_ROOM];
static char g_room[FUZZ_ROOM + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void add_letters(fuzz_word *word, const uint8_t *letters, size_t count) {
    if (count > 0) memcpy(word->letters + word->length, letters, count);
    word->length += count;
}

static void make_words(const uint8_t *head, const uint8_t *data, size_t size) {
    size_t middle = head[1] % (size + 1);
    size_t place = head[2] % (middle + 1);
    size_t removed = head[3] % (middle - place + 1);
    g_words[0].length = 0;
    g_words[1].length = 0;
    add_letters(&g_words[0], data, middle);
    if (head[0] % 2 == 1) add_letters(&g_words[1], data, place);
    add_letters(&g_words[1], data + middle, size - middle);
    if (head[0] % 2 == 1) add_letters(&g_words[1], data + place + removed, middle - place - removed);
}

static core_str_t spell(uint32_t which) {
    core_buf_t into;
    require(core_buf_init(&into, g_texts[which], sizeof g_texts[which]));
    for (size_t index = 0; index < g_words[which].length; index++) {
        uint8_t letter = g_words[which].letters[index];
        core_buf_put_str(&into, splice_kit_text(g_spelling[letter % (sizeof g_spelling / sizeof g_spelling[0])]));
    }
    require(!core_buf_overflow(&into));
    return core_buf_str(&into);
}

static core_str_t raw(uint32_t which) {
    return (core_str_t){(const char *)g_words[which].letters, g_words[which].length};
}

static splice_answer apply(core_str_t before, const splice_change *change, size_t room, core_str_t *written) {
    core_buf_t into;
    splice_answer answer;
    g_room[room] = FUZZ_BEHIND;
    require(core_buf_init(&into, g_room, room));
    answer = splice_apply(before, change, &into);
    require(g_room[room] == FUZZ_BEHIND && !core_buf_overflow(&into));
    require(answer == SPLICE_APPLIED || core_buf_len(&into) == 0);
    *written = core_buf_str(&into);
    return answer;
}

static void check_apply(core_str_t before, core_str_t after, const splice_change *change) {
    core_str_t written;
    require(apply(before, change, after.len + 1, &written) == SPLICE_APPLIED && core_str_eq(written, after));
    require(apply(before, change, after.len, &written) == (after.len == 0 ? SPLICE_APPLIED : SPLICE_NO_ROOM));
}

static core_str_t first_letter(core_str_t text, bool readable) {
    size_t end = 1;
    while (readable && splice_kit_inside(text, end)) end++;
    return splice_kit_part(text, 0, end);
}

static core_str_t last_letter(core_str_t text, bool readable) {
    size_t from = text.len - 1;
    while (readable && splice_kit_inside(text, from)) from--;
    return splice_kit_part(text, from, text.len);
}

static void check_cuts(core_str_t text, size_t place, size_t end) {
    require(!splice_kit_inside(text, place) && !splice_kit_inside(text, end));
}

static void check_piece(core_str_t before, core_str_t after, const splice_change *change) {
    bool readable = splice_kit_readable(before) && splice_kit_readable(after);
    size_t old_end = change->place + change->removed;
    size_t new_end = change->place + change->bytes.len;
    core_str_t gone = splice_kit_part(before, change->place, old_end);
    require(core_str_eq(splice_kit_part(before, 0, change->place), splice_kit_part(after, 0, change->place)));
    require(core_str_eq(splice_kit_part(before, old_end, before.len), splice_kit_part(after, new_end, after.len)));
    if (readable) {
        check_cuts(before, change->place, old_end);
        check_cuts(after, change->place, new_end);
    }
    if (gone.len == 0 || change->bytes.len == 0) return;
    require(!core_str_eq(first_letter(gone, readable), first_letter(change->bytes, readable)));
    require(!core_str_eq(last_letter(gone, readable), last_letter(change->bytes, readable)));
}

static void check_beginning(core_str_t before, core_str_t after, size_t place) {
    bool readable = splice_kit_readable(before) && splice_kit_readable(after);
    size_t common = 0;
    for (size_t index = 0; index < before.len && index < after.len && before.ptr[index] == after.ptr[index]; index++) {
        if (!readable || !splice_kit_inside(before, index + 1)) common = index + 1;
    }
    require(place == common);
}

static void check_wrong_change(core_str_t before, const uint8_t *numbers) {
    splice_change change = {0, 0, splice_kit_text("xyz")};
    core_str_t written;
    bool fits;
    memcpy(&change.place, numbers, sizeof change.place);
    memcpy(&change.removed, numbers + sizeof change.place, sizeof change.removed);
    if (numbers[7] % 2 == 0) change.place %= before.len + 2;
    if (numbers[15] % 2 == 0) change.removed %= before.len + 2;
    fits = change.place <= before.len && change.removed <= before.len - change.place;
    require(apply(before, &change, FUZZ_ROOM, &written) == (fits ? SPLICE_APPLIED : SPLICE_NO_FIT));
    require(!fits || written.len == before.len - change.removed + change.bytes.len);
}

static void check_pair(core_str_t before, core_str_t after, const uint8_t *numbers) {
    splice_change change;
    splice_kind kind = splice_of(before, after, &change);
    require(kind == splice_kit_kind(before, after));
    check_apply(before, after, &change);
    check_wrong_change(before, numbers);
    if (kind == SPLICE_SAME) {
        require(change.place == 0 && change.removed == 0 && change.bytes.len == 0 && change.bytes.ptr == NULL);
        return;
    }
    check_piece(before, after, &change);
    check_beginning(before, after, change.place);
    if (before.len <= FUZZ_SMALL && after.len <= FUZZ_SMALL) require(splice_kit_is_smallest(before, after, &change));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < FUZZ_HEAD) return 0;
    size -= FUZZ_HEAD;
    make_words(data, data + FUZZ_HEAD, size < FUZZ_LETTERS ? size : FUZZ_LETTERS);
    check_pair(raw(0), raw(1), data + 4);
    check_pair(spell(0), spell(1), data + 4);
    return 0;
}
