#include <stdlib.h>
#include <string.h>

#include "lib/ds/shgit/tests/shgit_golden.h"
#include "lib/ds/shgit/tests/shgit_kit.h"
#include "lib/fmt/sha256/sha256.h"

enum { KIT_SIDES = 3, KIT_TEXTS = 512, KIT_TURNS = 4000000 };

typedef struct kit_tree {
    core_str_t texts[KIT_TEXTS];
    size_t text_count;
    bool hidden;
    bool shared_base;
    core_str_t shared_text;
    treerows_overlay overlay;
    treerows_view view;
} kit_tree;

static const char g_guard = 'Z';
static kit_tree g_trees[KIT_SIDES];
static shgit_memory g_memory;
static shgit_run g_run;
static bool g_hide_latest;

static bool kit_find(void *context, core_str_t path, treerows_entry *entry) {
    const kit_tree *tree = context;
    return treerows_find(&tree->view, path, entry);
}

static bool kit_list(void *context, core_str_t folder, treerows_cursor *cursor, treerows_entry *entry) {
    const kit_tree *tree = context;
    return treerows_list(&tree->view, folder, cursor, entry);
}

static bool kit_bytes(void *context, const treerows_row *row, core_str_t *bytes) {
    const kit_tree *tree = context;
    size_t slot = ((size_t)row->zero[0] << 8u) | row->zero[1];
    if (tree->hidden) return false;
    if (tree->shared_base && slot == UINT16_MAX) {
        *bytes = tree->shared_text;
        return true;
    }
    if (slot >= tree->text_count) return false;
    *bytes = tree->texts[slot];
    return true;
}

static const treerows_port g_ports[KIT_SIDES] = {
    {&g_trees[0], kit_find, kit_list, kit_bytes},
    {&g_trees[1], kit_find, kit_list, kit_bytes},
    {&g_trees[2], kit_find, kit_list, kit_bytes},
};

const treerows_port *shgit_kit_port(size_t side) {
    return side < KIT_SIDES ? &g_ports[side] : NULL;
}

shgit_memory *shgit_kit_memory(void) {
    return &g_memory;
}

void shgit_kit_hide_latest(bool hide) {
    g_hide_latest = hide;
}

void shgit_kit_hide_bytes(size_t side, bool hide) {
    if (side < KIT_SIDES) g_trees[side].hidden = hide;
}

static treerows_row row_of(kit_tree *tree, treerows_mode mode, const char *text, size_t bytes) {
    treerows_row row = {.size = mode == TREEROWS_REPOSITORY ? 0 : bytes};
    size_t slot = tree->text_count;
    row.mode = mode & UINT8_MAX;
    if (mode == TREEROWS_GONE) return row;
    if (!sha256_of(text, bytes, row.content)) abort();
    tree->texts[slot] = (core_str_t){text, bytes};
    tree->text_count++;
    row.zero[0] = (slot >> 8u) & UINT8_MAX;
    row.zero[1] = slot & UINT8_MAX;
    return row;
}

bool shgit_kit_clear(void) {
    g_hide_latest = false;
    for (size_t side = 0; side < KIT_SIDES; side++) {
        memset(&g_trees[side], 0, sizeof g_trees[side]);
        g_trees[side].view.overlay = &g_trees[side].overlay;
    }
    return true;
}

bool shgit_kit_set(size_t side, const char *path, treerows_mode mode, core_str_t text) {
    kit_tree *tree;
    treerows_row row;
    if (side >= KIT_SIDES) return false;
    tree = &g_trees[side];
    if (mode != TREEROWS_GONE && tree->text_count >= KIT_TEXTS) return false;
    row = row_of(tree, mode, text.ptr, text.len);
    return treerows_set(&tree->overlay, core_str_from_cstr(path), &row) == TREEROWS_SET;
}

bool shgit_kit_set_base(size_t side, const treerows_base *base, core_str_t text) {
    kit_tree *tree;
    if (side >= KIT_SIDES) return false;
    tree = &g_trees[side];
    tree->view.base = *base;
    tree->shared_base = true;
    tree->shared_text = text;
    return true;
}

bool shgit_kit_open(void) {
    if (!shgit_kit_clear()) return false;
    for (size_t index = 0; index < shgit_golden_file_count; index++) {
        const shgit_golden_file *file = &shgit_golden_files[index];
        for (size_t side = 0; side < KIT_SIDES; side++) {
            const shgit_golden_side *entry = &file->sides[side];
            if (entry->mode == TREEROWS_GONE) continue;
            if (!shgit_kit_set(side, file->path, entry->mode, (core_str_t){entry->text, entry->bytes})) return false;
        }
    }
    return true;
}

static void begin_said(shgit_kit_said *said) {
    said->answer = SHGIT_MORE;
    said->exit_code = 0;
    said->turns = 0;
    said->over = false;
    said->change_count = 0;
    said->output_length = 0;
    said->errors_length = 0;
    said->output[0] = '\0';
    said->errors[0] = '\0';
}

static bool empty_text(shgit_text *text, char *into, size_t *length) {
    if (text->length > text->most || text->bytes[text->most] != g_guard) return false;
    if (text->length >= SHGIT_KIT_ROOM - *length) return false;
    memcpy(into + *length, text->bytes, text->length);
    *length += text->length;
    into[*length] = '\0';
    text->length = 0;
    return true;
}

void shgit_kit_call(const shgit_call *call, size_t budget, size_t room, shgit_kit_said *said) {
    static char output_bytes[SHGIT_KIT_ROOM + 1];
    static char error_bytes[SHGIT_KIT_ROOM + 1];
    shgit_text output = {output_bytes, room, 0};
    shgit_text errors = {error_bytes, room, 0};
    begin_said(said);
    output_bytes[room] = g_guard;
    error_bytes[room] = g_guard;
    shgit_begin(&g_run, call);
    while ((said->answer == SHGIT_MORE || said->answer == SHGIT_FULL) && said->turns < KIT_TURNS) {
        said->answer = shgit_turn(&g_run, budget, &output, &errors);
        said->turns++;
        said->over = !empty_text(&output, said->output, &said->output_length) || !empty_text(&errors, said->errors, &said->errors_length);
        if (said->over) return;
    }
    said->exit_code = g_run.exit_code;
    said->change_count = shgit_change_count(&g_run);
}

void shgit_kit_run(const char *words, size_t budget, size_t room, shgit_kit_said *said) {
    static core_str_t parts[SHGIT_KIT_WORDS];
    core_str_t rest = core_str_from_cstr(words);
    core_str_t bar = {"|", 1};
    shgit_call call = {
        .words = parts,
        .place = {"/tree", 5},
        .title = {"workspace 4 on version 12", 25},
        .work = &g_ports[SHGIT_KIT_WORK],
        .version = &g_ports[SHGIT_KIT_VERSION],
        .latest = g_hide_latest ? NULL : &g_ports[SHGIT_KIT_LATEST],
        .memory = &g_memory,
    };
    bool more = true;
    while (more && call.count < SHGIT_KIT_WORDS) {
        more = core_str_split_once(rest, bar, &parts[call.count], &rest);
        call.count++;
    }
    shgit_kit_call(&call, budget, room, said);
}

bool shgit_kit_change(size_t index, shgit_change *change) {
    return shgit_change_at(&g_run, index, change);
}
