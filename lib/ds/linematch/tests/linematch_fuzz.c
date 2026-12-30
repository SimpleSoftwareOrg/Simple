#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/linematch/tests/linematch_kit.h"

enum { LINE_ROOM = 15, PLACES = LINE_ROOM + 1, TEXT_ROOM = 90, ROWS = 8, RAW_ROOM = 256, SPELLINGS = 3, SIGNS_BEFORE_WALK = 9 };

typedef struct fuzz_input {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_input;

typedef struct fuzz_row {
    char text[TEXT_ROOM + 1];
    uint32_t ends[PLACES];
} fuzz_row;

typedef struct fuzz_times {
    const char *text;
    uint32_t least;
    uint32_t most;
} fuzz_times;

static const char *const line_signs[] = {"a", "b", "c", " ", "\xD0\xB6"};
static const char *const atoms[] = {"a", "b", "c", "\xD0\xB6", ".", "[ab]", "[^a]", "\\w", "\\W", "\\s", "^", "$", "\\b", "\\<", "\\>", "\\B"};
static const fuzz_times times[] = {
    {"*", 0, LINE_ROOM + 1},   {"+", 1, LINE_ROOM + 2},    {"?", 0, 1},     {"{0}", 0, 0},   {"{1}", 1, 1},   {"{2}", 2, 2},   {"{0,1}", 0, 1},
    {"{0,2}", 0, 2},           {"{1,2}", 1, 2},            {"{1,3}", 1, 3}, {"{2,3}", 2, 3}, {"{2,4}", 2, 4}, {"{,2}", 0, 2},  {"{2,}", 2, LINE_ROOM + 3},
    {"{1,}", 1, LINE_ROOM + 2}, {"{,}", 0, LINE_ROOM + 1},
};

static char line_room[LINE_ROOM];
static core_str_t line;
static fuzz_row rows[ROWS];
static fuzz_row other;
static uint32_t row_count;
static char raw[RAW_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static uint32_t next(fuzz_input *input) {
    return input->place < input->size ? input->data[input->place++] : 0u;
}

static uint32_t sign_at(size_t place) {
    return place < line.len ? (unsigned char)line.ptr[place] : 0u;
}

static bool is_rest_at(size_t place) {
    return (sign_at(place) & 0xC0u) == 0x80u;
}

static bool is_word_at(size_t place) {
    return sign_at(place) != 0u && sign_at(place) != ' ';
}

static void make_line(fuzz_input *input) {
    char built[LINE_ROOM];
    size_t length = 0;
    for (uint32_t left = next(input) % PLACES; left > 0; left--) {
        const char *sign = line_signs[next(input) % (sizeof line_signs / sizeof line_signs[0])];
        size_t bytes = strlen(sign);
        if (length + bytes > sizeof built) {
            break;
        }
        memcpy(built + length, sign, bytes);
        length += bytes;
    }
    line = (core_str_t){line_room + LINE_ROOM - length, length};
    memcpy(line_room + LINE_ROOM - length, built, length);
}

static bool looks(uint32_t atom, size_t place) {
    bool before = place > 0 && is_word_at(place - 1u);
    bool after = is_word_at(place);
    const bool answers[] = {place == 0, place == line.len, before != after, !before && after, before && !after, before == after};
    return answers[atom - 10u];
}

static bool takes(uint32_t atom, size_t place) {
    uint32_t sign = sign_at(place);
    bool letter = sign == 'a' || sign == 'b';
    const bool answers[] = {sign == 'a', sign == 'b', sign == 'c', sign >= 0x80u, true, letter, sign != 'a', sign != ' ', sign == ' ', sign == ' '};
    return place < line.len && !is_rest_at(place) && answers[atom];
}

static uint32_t atom_ends(uint32_t atom, size_t place) {
    size_t behind = place + (sign_at(place) >= 0x80u ? 2u : 1u);
    if (atom > SIGNS_BEFORE_WALK) {
        return looks(atom, place) ? 1u << place : 0u;
    }
    return takes(atom, place) ? 1u << behind : 0u;
}

static void push_atom(uint32_t atom) {
    fuzz_row *row = &rows[row_count];
    if (row_count == ROWS) {
        return;
    }
    memset(row, 0, sizeof *row);
    memcpy(row->text, atoms[atom], strlen(atoms[atom]));
    for (size_t place = 0; place <= line.len; place++) {
        row->ends[place] = atom_ends(atom, place);
    }
    row_count++;
}

static void join(uint32_t *ends, const uint32_t *behind) {
    for (size_t place = 0; place <= line.len; place++) {
        uint32_t joined = 0;
        for (size_t end = 0; end <= line.len; end++) {
            joined |= (ends[place] >> end & 1u) != 0u ? behind[end] : 0u;
        }
        ends[place] = joined;
    }
}

static bool write_text(char *into, const char *const *parts, size_t count) {
    char built[TEXT_ROOM + 1] = {0};
    size_t length = 0;
    for (size_t place = 0; place < count; place++) {
        size_t bytes = strlen(parts[place]);
        if (length + bytes > TEXT_ROOM) {
            return false;
        }
        memcpy(built + length, parts[place], bytes);
        length += bytes;
    }
    memcpy(into, built, sizeof built);
    return true;
}

static void pair_rows(bool either) {
    fuzz_row *left = &rows[row_count - 2u];
    const fuzz_row *right = &rows[row_count - 1u];
    const char *const whole[] = {"(", left->text, "|", right->text, ")"};
    const char *const behind[] = {left->text, right->text};
    row_count--;
    if (!(either ? write_text(left->text, whole, 5) : write_text(left->text, behind, 2))) {
        return;
    }
    if (!either) {
        join(left->ends, right->ends);
        return;
    }
    for (size_t place = 0; place <= line.len; place++) {
        left->ends[place] |= right->ends[place];
    }
}

static void repeat_row(const fuzz_times *count) {
    fuzz_row *row = &rows[row_count - 1u];
    const char *const parts[] = {"(", row->text, ")", count->text};
    uint32_t ends[PLACES] = {0};
    if (!write_text(row->text, parts, 4)) {
        return;
    }
    other = *row;
    memset(row->ends, 0, sizeof row->ends);
    for (size_t place = 0; place <= line.len; place++) {
        ends[place] = 1u << place;
    }
    for (uint32_t done = 0; done <= count->most; done++) {
        for (size_t place = 0; done >= count->least && place <= line.len; place++) {
            row->ends[place] |= ends[place];
        }
        join(ends, other.ends);
    }
}

static void build_step(fuzz_input *input) {
    uint32_t choice = next(input) % 10u;
    if (choice < 5u || row_count == 0u) {
        push_atom(next(input) % (sizeof atoms / sizeof atoms[0]));
    } else if (choice < 7u) {
        repeat_row(&times[next(input) % (sizeof times / sizeof times[0])]);
    } else if (row_count > 1u) {
        pair_rows(choice == 7u);
    }
}

static size_t first_begin(const fuzz_row *row, size_t from) {
    size_t place = from;
    while (place <= line.len && (row->ends[place] == 0u || is_rest_at(place))) {
        place++;
    }
    return place;
}

static uint32_t highest(uint32_t bits) {
    uint32_t place = 0;
    while (bits >> place > 1u) {
        place++;
    }
    return place;
}

static void compare(const fuzz_row *row, size_t from) {
    const linematch_memory *memory = linematch_kit_memory();
    size_t begin = first_begin(row, from);
    bool found = linematch_kit_find(line, from);
    fuzz_require(found == (begin <= line.len));
    if (!found) {
        return;
    }
    fuzz_require(memory->found[0] == begin && memory->found[1] == highest(row->ends[begin]));
    fuzz_require(linematch_kit_sound(from, line.len));
}

static void check_built(fuzz_input *input) {
    size_t from = next(input) % (line.len + 1u);
    linematch_rc reason;
    row_count = 0;
    while (input->place < input->size) {
        build_step(input);
    }
    if (row_count == 0u) {
        return;
    }
    reason = linematch_kit_read(rows[row_count - 1u].text, "E");
    if (reason != LINEMATCH_GOOD) {
        fuzz_require(reason == LINEMATCH_TOO_LARGE && linematch_kit_empty());
        return;
    }
    compare(&rows[row_count - 1u], from);
}

static void find_raw(core_str_t text) {
    for (size_t from = 0; from <= text.len; from++) {
        fuzz_require(!linematch_kit_find(text, from) || linematch_kit_sound(from, text.len));
    }
}

static void check_raw(fuzz_input *input) {
    static const char spellings[] = "GEF";
    uint32_t choice = next(input);
    size_t left = input->size - input->place;
    size_t length = left < RAW_ROOM ? left : RAW_ROOM;
    char kind[4] = {spellings[choice % SPELLINGS], (choice & 0x10u) != 0u ? 'i' : ' ', (choice & 0x20u) != 0u ? 'w' : ' ', (choice & 0x40u) != 0u ? 'x' : ' '};
    core_str_t text = {raw + RAW_ROOM - length, length};
    if (length > 0u) {
        memcpy(raw + RAW_ROOM - length, input->data + input->place, length);
    }
    if (linematch_kit_compile(text, (core_str_t){kind, sizeof kind}) != LINEMATCH_GOOD) {
        fuzz_require(linematch_kit_empty());
        return;
    }
    find_raw(line);
    fuzz_require(!linematch_kit_find(text, 0) || linematch_kit_sound(0, text.len));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input input = {.data = data, .size = size};
    uint32_t choice = next(&input);
    make_line(&input);
    if ((choice & 1u) != 0u) {
        check_raw(&input);
    } else {
        check_built(&input);
    }
    return 0;
}
