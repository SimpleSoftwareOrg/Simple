#include <stdlib.h>
#include <string.h>

#include "lib/ds/shrun/tests/shrun_golden.h"
#include "lib/ds/shrun/tests/shrun_kit.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/testfit/testfit.h"

enum {
    SHRUN_KIT_FILES = 64,
    SHRUN_KIT_TEXTS = 128,
    SHRUN_KIT_PATHS = 4096
};

typedef struct shrun_kit_tree {
    treerows_row rows[SHRUN_KIT_FILES];
    char paths[SHRUN_KIT_PATHS];
    core_str_t texts[SHRUN_KIT_TEXTS];
    uint8_t digests[SHRUN_KIT_TEXTS][TREEROWS_DIGEST_BYTES];
    size_t text_count;
    treerows_overlay overlay;
    treerows_view view;
} shrun_kit_tree;

static shrun_kit_tree g_tree;
static shrun g_run;
static shline g_line;
static bool g_extras;

static bool shrun_kit_find(void *context, core_str_t path, treerows_entry *entry) {
    const shrun_kit_tree *tree = context;
    return treerows_find(&tree->view, path, entry);
}

static bool shrun_kit_list(void *context, core_str_t folder, treerows_cursor *cursor, treerows_entry *entry) {
    const shrun_kit_tree *tree = context;
    return treerows_list(&tree->view, folder, cursor, entry);
}

static bool shrun_kit_bytes(void *context, const treerows_row *row, core_str_t *bytes) {
    const shrun_kit_tree *tree = context;
    if (row->size == 0) {
        *bytes = (core_str_t){NULL, 0};
        return true;
    }
    for (size_t index = 0; index < tree->text_count; index++) {
        if (memcmp(tree->digests[index], row->content, TREEROWS_DIGEST_BYTES) == 0) {
            *bytes = tree->texts[index];
            return true;
        }
    }
    return false;
}

static const treerows_port g_port = {&g_tree, shrun_kit_find, shrun_kit_list, shrun_kit_bytes};

const treerows_port *shrun_kit_port(void) {
    return &g_port;
}

const shrun *shrun_kit_last_run(void) {
    return &g_run;
}

void shrun_kit_use_extras(bool extras) {
    g_extras = extras;
}

static bool shrun_kit_row_of(treerows_mode mode, core_str_t bytes, treerows_row *row) {
    uint8_t digest[TREEROWS_DIGEST_BYTES];
    if (g_tree.text_count >= SHRUN_KIT_TEXTS) return false;
    if (!sha256_of(bytes.len == 0 ? "" : bytes.ptr, bytes.len, digest)) return false;
    *row = (treerows_row){.size = mode == TREEROWS_REPOSITORY ? 0 : bytes.len};
    row->mode = mode & UINT8_MAX;
    memcpy(row->content, digest, TREEROWS_DIGEST_BYTES);
    g_tree.texts[g_tree.text_count] = bytes;
    memcpy(g_tree.digests[g_tree.text_count], digest, TREEROWS_DIGEST_BYTES);
    g_tree.text_count++;
    return true;
}

static bool shrun_kit_add_base(const shrun_golden_file *file) {
    treerows_base *base = &g_tree.view.base;
    size_t length = strlen(file->path);
    treerows_row *row = &g_tree.rows[base->count];
    if (base->count >= SHRUN_KIT_FILES || length > sizeof g_tree.paths - base->path_bytes) return false;
    if (!shrun_kit_row_of(TREEROWS_PLAIN, core_str_from_cstr(file->text), row)) return false;
    row->path_at = base->path_bytes;
    row->path_length = testfit_u8(length);
    memcpy(g_tree.paths + base->path_bytes, file->path, length);
    base->path_bytes += row->path_length;
    base->count++;
    return true;
}

bool shrun_kit_open(void) {
    treerows_base *base = &g_tree.view.base;
    memset(&g_tree, 0, sizeof g_tree);
    g_extras = false;
    for (size_t index = 0; index < shrun_golden_file_count; index++) {
        if (!shrun_kit_add_base(&shrun_golden_files[index])) return false;
    }
    base->rows = g_tree.rows;
    base->paths = g_tree.paths;
    g_tree.view.overlay = &g_tree.overlay;
    return treerows_base_sound(base);
}

bool shrun_kit_set_bytes(const char *path, treerows_mode mode, core_str_t bytes) {
    treerows_row row = {0};
    if (!shrun_kit_row_of(mode, bytes, &row)) return false;
    return treerows_set(&g_tree.overlay, core_str_from_cstr(path), &row) == TREEROWS_SET;
}

bool shrun_kit_set(const char *path, treerows_mode mode, const char *text) {
    return shrun_kit_set_bytes(path, mode, core_str_from_cstr(text));
}

static void shrun_kit_put(char *into, size_t *length, core_str_t text, bool *over) {
    if (text.len >= SHRUN_KIT_ROOM - *length) {
        *over = true;
        return;
    }
    if (text.len != 0) memcpy(into + *length, text.ptr, text.len);
    *length += text.len;
    into[*length] = 0;
}

static void shrun_kit_copy_one(shrun_kit_said *said, const shrun_change *change, bool *over) {
    if (change->kind == SHRUN_NOTE) {
        shrun_kit_put(said->changes, &said->changes_length, core_str_from_cstr("!"), over);
        shrun_kit_put(said->changes, &said->changes_length, change->content, over);
    } else if (change->kind == SHRUN_GONE) {
        shrun_kit_put(said->changes, &said->changes_length, change->path, over);
        shrun_kit_put(said->changes, &said->changes_length, core_str_from_cstr("-"), over);
    } else {
        shrun_kit_put(said->changes, &said->changes_length, change->path, over);
        shrun_kit_put(said->changes, &said->changes_length, core_str_from_cstr("="), over);
        shrun_kit_put(said->changes, &said->changes_length, change->content, over);
    }
}

static bool shrun_kit_copy_changes(shrun_kit_said *said) {
    bool over = false;
    said->change_count = shrun_change_count(&g_run);
    said->changes_length = 0;
    said->changes[0] = 0;
    for (size_t index = 0; index < said->change_count; index++) {
        shrun_change change = {0};
        if (!shrun_change_at(&g_run, index, &change)) return false;
        if (index != 0) shrun_kit_put(said->changes, &said->changes_length, core_str_from_cstr("|"), &over);
        shrun_kit_copy_one(said, &change, &over);
    }
    return !over;
}

static bool shrun_kit_is_clean(void) {
    const shrun_capture *err = &g_run.captures[1];
    if (g_run.answer != SHRUN_DONE) return true;
    if (g_run.depth != 0 || g_run.word_count != 0 || g_run.letter_count != 0 || g_run.mark != 0) return false;
    if (g_run.low != err->from + err->length) return false;
    return g_run.high == SHRUN_POOL;
}

static bool shrun_kit_store_result(shrun_kit_said *said) {
    shrun_said result = shrun_result(&g_run);
    bool over = false;
    said->exit_code = result.exit_code;
    said->output_length = 0;
    said->errors_length = 0;
    said->output[0] = 0;
    said->errors[0] = 0;
    shrun_kit_put(said->output, &said->output_length, result.output, &over);
    shrun_kit_put(said->errors, &said->errors_length, result.errors, &over);
    return !over;
}

static void shrun_kit_finish(shrun_kit_said *said, const uint8_t before[TREEROWS_DIGEST_BYTES], bool digested) {
    uint8_t after[TREEROWS_DIGEST_BYTES];
    shrun_change dummy = {0};
    bool digested_after = treerows_digest(&g_tree.view, after);
    said->tree_same = digested && digested_after && memcmp(before, after, TREEROWS_DIGEST_BYTES) == 0;
    said->clean = shrun_kit_store_result(said) && shrun_kit_is_clean();
    if (said->answer == SHRUN_DONE) {
        said->zero_changes = true;
        said->clean = shrun_kit_copy_changes(said) && said->clean;
    } else {
        said->change_count = shrun_change_count(&g_run);
        said->zero_changes = said->change_count == 0 && !shrun_change_at(&g_run, 0, &dummy);
    }
}

static void shrun_kit_run_call(const shrun_call *call, size_t budget, shrun_kit_said *said) {
    uint8_t before[TREEROWS_DIGEST_BYTES];
    memset(said, 0, sizeof *said);
    said->answer = SHRUN_MORE;
    bool digested = treerows_digest(&g_tree.view, before);
    shrun_begin(&g_run, call);
    while (said->answer == SHRUN_MORE && said->turns < SHRUN_KIT_TURNS) {
        said->answer = shrun_turn(&g_run, budget);
        said->turns++;
    }
    shrun_kit_finish(said, before, digested);
}

void shrun_kit_run_line(const shline *line, const core_str_t *input, size_t budget, shrun_kit_said *said) {
    size_t word_count = 0;
    const shrun_word *words = shrun_words_table(g_extras, &word_count);
    shrun_call call = {
        .line = line,
        .words = words,
        .count = word_count,
        .place = {"/tree", 5},
        .tree = &g_port,
        .input = input != NULL ? *input : (core_str_t){0},
        .has_input = input != NULL,
    };
    shrun_kit_run_call(&call, budget, said);
}

static void shrun_kit_read(const char *line) {
    if (shline_read(&g_line, core_str_from_cstr(line)) != g_line.answer) abort();
}

void shrun_kit_run_with(const char *line, core_str_t input, size_t budget, shrun_kit_said *said) {
    shrun_kit_read(line);
    shrun_kit_run_line(&g_line, &input, budget, said);
}

void shrun_kit_run(const char *line, size_t budget, shrun_kit_said *said) {
    shrun_kit_read(line);
    shrun_kit_run_line(&g_line, NULL, budget, said);
}

void shrun_kit_run_custom(const char *line, const shrun_call *spec, size_t budget, shrun_kit_said *said) {
    shrun_call call = *spec;
    shrun_kit_read(line);
    call.line = &g_line;
    shrun_kit_run_call(&call, budget, said);
}
