#include "lib/drv/treeput/tests/treeput_kit.h"
#include "lib/sim/testfit/testfit.h"

#include <string.h>

enum { DEEPEST = 3, PATH_ROOM = 12, NO_PATH = TREEPUTKIT_PATHS, MODES = 5, STEP_BYTES = 8, LETTERS = 26, LINKS = 6 };

static const char *const names[TREEPUTKIT_NAMES] = {"a", "a-", "b.c", "\xc3\xa9"};
static const char *const targets[LINKS] = {"a", "../a", "../../outside", "../../../outside/a", "/dev/null", "b.c/none"};
static const char letters[] = "abcdefghijklmnopqrstuvwxyz";
static const treerows_mode modes[MODES] = {TREEROWS_GONE, TREEROWS_PLAIN, TREEROWS_EXECUTABLE, TREEROWS_LINK, TREEROWS_REPOSITORY};
static char paths[TREEPUTKIT_PATHS][PATH_ROOM];
static char texts[TREEPUTKIT_TEXTS][TREEPUTKIT_TEXT_ROOM];

static uint32_t folder_of(uint32_t number) {
    return number < TREEPUTKIT_NAMES ? NO_PATH : number / TREEPUTKIT_NAMES - 1u;
}

core_str_t treeputkit_path(uint32_t number) {
    char *text = paths[number];
    uint32_t chain[DEEPEST];
    uint32_t depth = 0;
    size_t length = 0;
    for (uint32_t step = number; step != NO_PATH; step = folder_of(step)) {
        chain[depth] = step;
        depth++;
    }
    while (depth != 0) {
        const char *name = names[chain[depth - 1u] % TREEPUTKIT_NAMES];
        memcpy(text + length, name, strlen(name));
        length += strlen(name);
        depth--;
        text[length] = depth == 0 ? '\0' : '/';
        length += depth == 0 ? 0 : 1u;
    }
    return (core_str_t){text, length};
}

uint32_t treeputkit_number(core_str_t path) {
    uint32_t number = 0;
    while (number < TREEPUTKIT_PATHS && !core_str_eq(treeputkit_path(number), path)) number++;
    return number;
}

treerows_row treeputkit_row(treerows_mode mode, uint8_t text) {
    const uint8_t number = text % TREEPUTKIT_TEXTS;
    treerows_row row = {.size = (uint64_t)number * STEP_BYTES};
    row.mode = mode & UINT8_MAX;
    memset(row.content, number + 1, sizeof row.content);
    if (mode == TREEROWS_LINK) row.size = strlen(targets[number % LINKS]);
    if (mode == TREEROWS_REPOSITORY || mode == TREEROWS_GONE) row.size = 0;
    return row;
}

bool treeputkit_same(const treerows_row *left, const treerows_row *right) {
    return left->mode == right->mode && left->size == right->size && memcmp(left->content, right->content, sizeof left->content) == 0;
}

bool treeputkit_bytes(void *context, const treerows_row *row, core_str_t *bytes) {
    const uint32_t number = row->content[0] - 1u;
    (void)context;
    if (number >= TREEPUTKIT_TEXTS) return false;
    if (row->mode == TREEROWS_LINK) {
        *bytes = core_str_from_cstr(targets[number % LINKS]);
        return true;
    }
    for (uint32_t place = 0; place < TREEPUTKIT_TEXT_ROOM; place++) texts[number][place] = letters[(number + place) % LETTERS];
    *bytes = (core_str_t){texts[number], (size_t)number * STEP_BYTES};
    return true;
}

static bool is_below(uint32_t number, uint32_t folder) {
    uint32_t step = folder_of(number);
    while (step != NO_PATH && step != folder) step = folder_of(step);
    return step == folder;
}

bool treeputkit_is_folder(const treeputkit_tree *tree, uint32_t number) {
    for (uint32_t other = 0; other < TREEPUTKIT_PATHS; other++) {
        if (tree->rows[other].mode != TREEROWS_GONE && is_below(other, number)) return true;
    }
    return false;
}

uint32_t treeputkit_entries(const treeputkit_tree *tree) {
    uint32_t count = 0;
    for (uint32_t number = 0; number < TREEPUTKIT_PATHS; number++) {
        count += tree->rows[number].mode != TREEROWS_GONE || treeputkit_is_folder(tree, number) ? 1u : 0u;
    }
    return count;
}

static bool lies_below_a_file(const treeputkit_tree *tree, uint32_t number) {
    for (uint32_t step = folder_of(number); step != NO_PATH; step = folder_of(step)) {
        if (tree->rows[step].mode != TREEROWS_GONE) return true;
    }
    return false;
}

static bool takes(const treeputkit_tree *tree, uint32_t number, const treerows_row *row) {
    if (number >= TREEPUTKIT_PATHS) return false;
    return row->mode == TREEROWS_GONE || !(treeputkit_is_folder(tree, number) || lies_below_a_file(tree, number));
}

bool treeputkit_set(treeputkit_tree *tree, uint32_t number, const treerows_row *row) {
    if (!takes(tree, number, row)) return false;
    tree->rows[number] = *row;
    return true;
}

bool treeputkit_put(treeputkit_tree *tree, const char *path, treerows_mode mode, uint8_t text) {
    const treerows_row row = treeputkit_row(mode, text);
    return treeputkit_set(tree, treeputkit_number(core_str_from_cstr(path)), &row);
}

void treeputkit_change(treeputkit_tree *tree, simrng_t *random, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const uint32_t number = testfit_u32(simrng_below(random, TREEPUTKIT_PATHS));
        const treerows_mode mode = modes[simrng_below(random, MODES)];
        const treerows_row row = treeputkit_row(mode, testfit_u8(simrng_below(random, TREEPUTKIT_TEXTS)));
        if (takes(tree, number, &row)) tree->rows[number] = row;
    }
}

static bool is_before(core_str_t left, core_str_t right) {
    const int order = memcmp(left.ptr, right.ptr, left.len < right.len ? left.len : right.len);
    return order == 0 ? left.len < right.len : order < 0;
}

static uint32_t next_path(const treeputkit_tree *tree, uint32_t last) {
    uint32_t best = NO_PATH;
    for (uint32_t number = 0; number < TREEPUTKIT_PATHS; number++) {
        if (tree->rows[number].mode == TREEROWS_GONE) continue;
        if (last != NO_PATH && !is_before(treeputkit_path(last), treeputkit_path(number))) continue;
        if (best == NO_PATH || is_before(treeputkit_path(number), treeputkit_path(best))) best = number;
    }
    return best;
}

void treeputkit_make(const treeputkit_tree *tree, treeputkit_version *version) {
    treerows_base base = {version->rows, version->paths, 0, 0};
    for (uint32_t number = next_path(tree, NO_PATH); number != NO_PATH; number = next_path(tree, number)) {
        const core_str_t path = treeputkit_path(number);
        treerows_row *row = &version->rows[base.count];
        *row = tree->rows[number];
        row->path_at = base.path_bytes;
        row->path_length = testfit_u8(path.len);
        memcpy(version->paths + base.path_bytes, path.ptr, path.len);
        base.path_bytes += row->path_length;
        base.count++;
    }
    version->view = (treerows_view){base, NULL};
}
