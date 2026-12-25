#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/madefiles/madefiles.h"

enum { MOST = 8, NAME_ROOM = 16, TEXT_ROOM = 256, KINDS = 9, TARGETS = 3, DIRTY = 0x5A };
enum { PIECES = 3, PIECE_BITS = 2, CLIMB = 3, FOLDER = 0x04, MAY_CLIMB = 0x08, TARGET_SHIFT = 4 };

typedef struct made_name {
    char text[NAME_ROOM];
    size_t length;
    bool climbs;
} made_name;

typedef struct made_input {
    const uint8_t *data;
    size_t size;
} made_input;

static madefiles_table g_table;
static const madefiles_table g_empty;
static madefiles_answer g_answer;
static made_name g_rows[MOST];
static core_str_t g_targets[MOST];
static made_name g_names[MOST];
static core_str_t g_paths[MOST];
static core_str_t g_expected[MOST];
static char g_text[TEXT_ROOM];
static size_t g_used;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t take(made_input *input) {
    uint8_t byte = 0;
    if (input->size == 0) return 0;
    byte = input->data[0];
    input->data++;
    input->size--;
    return byte;
}

static core_str_t text_of(const made_name *name) {
    return (core_str_t){name->text, name->length};
}

static size_t same_bytes(core_str_t text, size_t from, core_str_t part) {
    require(part.len <= text.len - from);
    require(core_str_eq((core_str_t){text.ptr + from, part.len}, part));
    return from + part.len;
}

static void check_same_text(core_str_t text) {
    size_t from = 0;
    for (uint32_t index = 0; index < g_table.count; index++) {
        from = same_bytes(text, from, g_table.rows[index].path);
        from = same_bytes(text, from, (core_str_t){"\t", 1});
        from = same_bytes(text, from, g_table.rows[index].target);
        from = same_bytes(text, from, (core_str_t){"\n", 1});
    }
    require(from == text.len);
}

static size_t end_of_lines(core_str_t text, uint32_t lines) {
    size_t from = 0;
    while (lines != 0 && from < text.len) {
        if (text.ptr[from] == '\n') lines--;
        from++;
    }
    require(lines == 0);
    return from;
}

static void any_table(core_str_t text) {
    madefiles_refusal refusal;
    memset(&g_table, DIRTY, sizeof g_table);
    refusal = madefiles_read(text, &g_table);
    if (refusal.fault == MADEFILES_GOOD) {
        require(refusal.line == 0);
        check_same_text(text);
        return;
    }
    require(memcmp(&g_table, &g_empty, sizeof g_table) == 0);
    require(refusal.line >= 1 && refusal.line <= MADEFILES_LINES + 1);
    text.len = end_of_lines(text, refusal.line - 1u);
    require(madefiles_read(text, &g_table).fault == MADEFILES_GOOD);
    require(g_table.count == refusal.line - 1u);
}

static void add_piece(made_name *name, const char *piece) {
    size_t length = strlen(piece);
    memcpy(name->text + name->length, piece, length);
    name->length += length;
}

static void make_name(made_name *name, uint8_t head, uint8_t pieces) {
    static const char *const words[] = {"a", "b", "ab", ".."};
    uint32_t count = (head & PIECES) + 1u;
    memset(name, 0, sizeof *name);
    for (uint32_t index = 0; index < count; index++) {
        uint32_t word = ((uint32_t)pieces >> (index * PIECE_BITS)) & PIECES;
        if (word == CLIMB && (head & MAY_CLIMB) == 0) word = 0;
        if (index != 0) add_piece(name, "/");
        add_piece(name, words[word]);
        name->climbs = name->climbs || word == CLIMB;
    }
}

static void add_text(core_str_t part) {
    memcpy(g_text + g_used, part.ptr, part.len);
    g_used += part.len;
}

static void make_rows(made_input *input, uint32_t count) {
    static const char *const targets[] = {"//x:a", "//x:b", "-"};
    g_used = 0;
    for (uint32_t index = 0; index < count; index++) {
        uint8_t head = take(input);
        make_name(&g_rows[index], head, take(input));
        if ((head & FOLDER) != 0) add_piece(&g_rows[index], "/");
        g_targets[index] = core_str_from_cstr(targets[((uint32_t)head >> TARGET_SHIFT) % TARGETS]);
        add_text(text_of(&g_rows[index]));
        add_text((core_str_t){"\t", 1});
        add_text(g_targets[index]);
        add_text((core_str_t){"\n", 1});
    }
}

static bool rows_are_good(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (g_rows[index].climbs) return false;
        for (uint32_t other = 0; other < index; other++) {
            if (core_str_eq(text_of(&g_rows[other]), text_of(&g_rows[index]))) return false;
        }
    }
    return true;
}

static bool target_named(core_str_t name, uint32_t rows, core_str_t *target) {
    for (uint32_t index = 0; index < rows; index++) {
        if (!core_str_eq(text_of(&g_rows[index]), name)) continue;
        *target = g_targets[index];
        return true;
    }
    return false;
}

static bool target_above(core_str_t path, uint32_t rows, core_str_t *target) {
    if (target_named(path, rows, target)) return true;
    for (size_t length = path.len; length != 0; length--) {
        if (path.ptr[length - 1u] != '/') continue;
        if (target_named((core_str_t){path.ptr, length}, rows, target)) return true;
    }
    return false;
}

static uint32_t put_expected(core_str_t target, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (core_str_eq(g_expected[index], target)) return count;
    }
    g_expected[count] = target;
    return count + 1u;
}

static void check_real(uint32_t index) {
    require(g_answer.kind == MADEFILES_REAL);
    require(g_answer.real.ptr == g_paths[index].ptr && g_answer.real.len == g_paths[index].len);
    require(g_answer.count == 0 && g_answer.targets[0].len == 0);
}

static void check_answer(uint32_t rows, uint32_t paths) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < paths; index++) {
        core_str_t target = {0};
        if (g_names[index].climbs || !target_above(g_paths[index], rows, &target) || target.ptr[0] == '-') {
            check_real(index);
            return;
        }
        count = put_expected(target, count);
    }
    require(g_answer.kind == (paths == 0 ? MADEFILES_NONE : MADEFILES_ALL_MADE));
    require(g_answer.count == count && g_answer.real.len == 0);
    for (uint32_t index = 0; index < count; index++) {
        require(core_str_eq(g_answer.targets[index], g_expected[index]));
    }
}

static void any_list(made_input input) {
    uint32_t rows = take(&input) % KINDS;
    uint32_t paths = take(&input) % KINDS;
    bool good = false;
    make_rows(&input, rows);
    good = madefiles_read((core_str_t){g_text, g_used}, &g_table).fault == MADEFILES_GOOD;
    require(good == rows_are_good(rows));
    if (!good) return;
    for (uint32_t index = 0; index < paths; index++) {
        uint8_t head = take(&input);
        make_name(&g_names[index], head, take(&input));
        g_paths[index] = text_of(&g_names[index]);
    }
    memset(&g_answer, DIRTY, sizeof g_answer);
    madefiles_sort(&g_table, g_paths, paths, &g_answer);
    check_answer(rows, paths);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    made_input input = {data, size};
    if (take(&input) % 2u == 0) {
        any_table((core_str_t){(const char *)input.data, input.size});
    } else {
        any_list(input);
    }
    return 0;
}
