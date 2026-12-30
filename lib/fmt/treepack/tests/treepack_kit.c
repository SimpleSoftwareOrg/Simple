#include <stdlib.h>
#include <string.h>

#include "lib/fmt/treepack/tests/treepack_kit.h"
#include "lib/sim/testfit/testfit.h"

enum {
    FOLDERS = 8,
    NAMES = 8,
    KINDS = 4,
    CHANCES = 3,
    MODES = 4,
    TEXTS = 6,
    SINGLE_SIZE = 9,
    SINGLE_TEXT = 9,
    MARK_BYTES = 9,
    RESULT_AT = 10,
    BASE_AT = 42,
    OLD_ROW_AT = 74,
    NEW_ROW_AT = 74,
    SIZE_BYTES = 8
};

typedef struct fixed_row {
    uint8_t mode;
    uint8_t shared;
    const char *suffix;
    uint8_t size;
    uint8_t text;
} fixed_row;

static const uint64_t treepack_kit_wide_size = 0x0102030405060708u;
static const char treepack_kit_digits[] = "0123456789";
static const treerows_mode treepack_kit_modes[MODES] = {
    TREEROWS_PLAIN, TREEROWS_EXECUTABLE, TREEROWS_LINK, TREEROWS_REPOSITORY};

static const uint8_t treepack_kit_mark[MARK_BYTES] = {'t', 'r', 'e', 'e', 'p', 'a', 'c', 'k', TREEPACK_VERSION};

static const uint8_t treepack_kit_old_digest[TREEROWS_DIGEST_BYTES] = {
    0xea, 0x82, 0xd9, 0xfd, 0x7d, 0x26, 0xf3, 0x1b, 0x02, 0x16, 0xeb, 0x1d, 0xea, 0xf9, 0x84, 0x58,
    0x3c, 0x1c, 0xa7, 0x84, 0x50, 0x6c, 0xb4, 0x85, 0xa0, 0xe1, 0xbb, 0x18, 0x6e, 0xc4, 0xab, 0x75};

static const uint8_t treepack_kit_new_digest[TREEROWS_DIGEST_BYTES] = {
    0xce, 0x15, 0x80, 0x4d, 0x9a, 0x60, 0xb2, 0xda, 0x9d, 0xc2, 0x06, 0xe5, 0x79, 0xcc, 0x57, 0x27,
    0xcc, 0x29, 0xb3, 0x3f, 0x03, 0x30, 0xba, 0x3a, 0x28, 0x85, 0x0c, 0x0e, 0xed, 0xdc, 0xd4, 0xcf};

void treepack_kit_begin(treepack_kit_tree *tree) {
    memset(tree, 0, sizeof *tree);
    tree->base.rows = tree->rows;
    tree->base.paths = tree->paths;
}

void treepack_kit_room_begin(treepack_kit_room *holder) {
    memset(holder, 0, sizeof *holder);
    holder->room.rows = holder->rows;
    holder->room.paths = holder->paths;
    holder->room.row_room = TREEPACK_KIT_ROWS;
    holder->room.path_room = TREEPACK_KIT_PATHS;
}

treerows_row treepack_kit_row(treerows_mode mode, uint64_t size, uint8_t text) {
    treerows_row row = {0};
    memset(row.content, text, sizeof row.content);
    row.mode = mode & UINT8_MAX;
    row.size = size;
    return row;
}

static void put(treepack_kit_tree *tree, const char *path, const treerows_row *spec) {
    if (!treepack_kit_put(tree, path, spec)) abort();
}

bool treepack_kit_put(treepack_kit_tree *tree, const char *path, const treerows_row *spec) {
    size_t length = strlen(path);
    treerows_row *row;
    if (tree->base.count == TREEPACK_KIT_ROWS || length > TREEPACK_KIT_PATHS - tree->base.path_bytes) return false;
    if (length > TREEROWS_PATH_MOST) return false;
    row = &tree->rows[tree->base.count];
    *row = *spec;
    row->path_at = tree->base.path_bytes;
    row->path_length = length & UINT8_MAX;
    memcpy(tree->paths + row->path_at, path, length);
    tree->base.path_bytes += row->path_length;
    tree->base.count++;
    return true;
}

void treepack_kit_old(treepack_kit_tree *tree) {
    treerows_row one = treepack_kit_row(TREEROWS_PLAIN, 3, 0x11);
    treerows_row two = treepack_kit_row(TREEROWS_EXECUTABLE, 5, 0x22);
    treerows_row three = treepack_kit_row(TREEROWS_LINK, 1, 0x33);
    treepack_kit_begin(tree);
    put(tree, "a/one.c", &one);
    put(tree, "a/two.c", &two);
    put(tree, "b", &three);
}

void treepack_kit_new(treepack_kit_tree *tree) {
    treerows_row one = treepack_kit_row(TREEROWS_PLAIN, 3, 0x11);
    treerows_row two = treepack_kit_row(TREEROWS_EXECUTABLE, 6, 0x44);
    treerows_row three = treepack_kit_row(TREEROWS_PLAIN, 5, 0x22);
    treepack_kit_begin(tree);
    put(tree, "a/one.c", &one);
    put(tree, "a/two.c", &two);
    put(tree, "a/two.h", &three);
}

treerows_view treepack_kit_view(const treepack_kit_tree *tree) {
    return (treerows_view){tree->base, NULL};
}

static bool same_row(const treerows_base *left, const treerows_base *right, uint32_t index) {
    const treerows_row *first = &left->rows[index];
    const treerows_row *second = &right->rows[index];
    if (first->path_length != second->path_length) return false;
    if (memcmp(left->paths + first->path_at, right->paths + second->path_at, first->path_length) != 0) return false;
    return first->mode == second->mode && first->size == second->size &&
           memcmp(first->content, second->content, sizeof first->content) == 0;
}

bool treepack_kit_same(const treerows_base *left, const treerows_base *right) {
    if (left->count != right->count) return false;
    for (uint32_t index = 0; index < left->count; index++) {
        if (!same_row(left, right, index)) return false;
    }
    return true;
}

bool treepack_kit_zero_base(const treerows_base *base) {
    static const treerows_base empty = {0};
    return memcmp(base, &empty, sizeof empty) == 0;
}

static uint32_t draw_below(simrng_t *random, uint32_t limit) {
    return testfit_u32(simrng_below(random, limit));
}

static void add_folder_children(simrng_t *random, treepack_kit_tree *tree, uint32_t folder) {
    char path[6] = {'f', treepack_kit_digits[folder], '/', 'n', '0', '\0'};
    for (uint32_t name = 0; name < NAMES; name++) {
        treerows_mode mode;
        uint8_t text;
        uint64_t size;
        treerows_row row;
        if (draw_below(random, CHANCES) == 0) continue;
        path[4] = treepack_kit_digits[name];
        mode = treepack_kit_modes[draw_below(random, MODES)];
        text = testfit_u8(draw_below(random, TEXTS) + 1u);
        size = mode == TREEROWS_REPOSITORY ? 0u : text * treepack_kit_wide_size;
        row = treepack_kit_row(mode, size, text);
        put(tree, path, &row);
    }
}

void treepack_kit_random(simrng_t *random, treepack_kit_tree *tree) {
    char single[3] = {'f', '0', '\0'};
    treerows_row row = treepack_kit_row(TREEROWS_PLAIN, SINGLE_SIZE, SINGLE_TEXT);
    treepack_kit_begin(tree);
    for (uint32_t folder = 0; folder < FOLDERS; folder++) {
        uint32_t kind = draw_below(random, KINDS);
        if (kind == 1u) {
            single[1] = treepack_kit_digits[folder];
            put(tree, single, &row);
        } else if (kind > 1u) {
            add_folder_children(random, tree, folder);
        }
    }
}

static size_t put_fixed_row(uint8_t *out, size_t place, const fixed_row *row) {
    size_t length = strlen(row->suffix);
    out[place] = row->mode;
    place++;
    out[place] = row->shared;
    place++;
    out[place] = testfit_u8(length);
    place++;
    memcpy(out + place, row->suffix, length);
    place += length;
    if (row->mode == TREEROWS_GONE) return place;
    out[place] = row->size;
    place += SIZE_BYTES;
    memset(out + place, row->text, TREEROWS_DIGEST_BYTES);
    return place + TREEROWS_DIGEST_BYTES;
}

void treepack_kit_fill_whole(uint8_t out[TREEPACK_KIT_WHOLE_BYTES]) {
    static const fixed_row rows[] = {
        {TREEROWS_PLAIN, 0, "a/one.c", 3, 0x11},
        {TREEROWS_EXECUTABLE, 2, "two.c", 5, 0x22},
        {TREEROWS_LINK, 0, "b", 1, 0x33},
    };
    size_t place = OLD_ROW_AT;
    memset(out, 0, TREEPACK_KIT_WHOLE_BYTES);
    memcpy(out, treepack_kit_mark, sizeof treepack_kit_mark);
    out[MARK_BYTES] = TREEPACK_WHOLE;
    memcpy(out + RESULT_AT, treepack_kit_old_digest, TREEROWS_DIGEST_BYTES);
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        place = put_fixed_row(out, place, &rows[index]);
    }
}

void treepack_kit_fill_step(uint8_t out[TREEPACK_KIT_STEP_BYTES]) {
    static const fixed_row rows[] = {
        {TREEROWS_EXECUTABLE, 0, "a/two.c", 6, 0x44},
        {TREEROWS_PLAIN, 6, "h", 5, 0x22},
        {TREEROWS_GONE, 0, "b", 0, 0},
    };
    size_t place = NEW_ROW_AT;
    memset(out, 0, TREEPACK_KIT_STEP_BYTES);
    memcpy(out, treepack_kit_mark, sizeof treepack_kit_mark);
    out[MARK_BYTES] = TREEPACK_DIFFERENCE;
    memcpy(out + RESULT_AT, treepack_kit_new_digest, TREEROWS_DIGEST_BYTES);
    memcpy(out + BASE_AT, treepack_kit_old_digest, TREEROWS_DIGEST_BYTES);
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        place = put_fixed_row(out, place, &rows[index]);
    }
}
