#include <stdlib.h>
#include <string.h>

#include "lib/ds/shwrite/tests/shwrite_kit.h"

enum { KIT_FILES = 64, KIT_FOLDERS = 8, KIT_TEXTS = 128 };

typedef struct kit_tree {
    core_str_t texts[KIT_TEXTS];
    uint8_t text_count;
    bool hidden;
    char folders[KIT_FOLDERS][TREEROWS_PATH_ROOM];
    size_t folder_count;
    treerows_overlay overlay;
    treerows_view view;
} kit_tree;

static kit_tree g_tree;
static shwrite_list g_list;
static shwrite_kit_state g_state;
static core_str_t g_words[SHWRITE_KIT_WORDS];

static const char *const g_rows_text =
    "row 1\nrow 2\nrow 3\nrow 4\nrow 5\nrow 6\nrow 7\nrow 8\nrow 9\nrow 10\n"
    "row 11\nrow 12\nrow 13\nrow 14\nrow 15\nrow 16\nrow 17\nrow 18\nrow 19\nrow 20\n"
    "row 21\nrow 22\nrow 23\nrow 24\nrow 25\nrow 26\nrow 27\nrow 28\nrow 29\nrow 30\n"
    "row 31\nrow 32\nrow 33\nrow 34\nrow 35\nrow 36\nrow 37\nrow 38\nrow 39\nrow 40\n";

static bool kit_is_folder(const kit_tree *tree, core_str_t path) {
    for (size_t index = 0; index < tree->folder_count; index++) {
        if (core_str_eq(path, core_str_from_cstr(tree->folders[index]))) return true;
    }
    return false;
}

static bool kit_find(void *context, core_str_t path, treerows_entry *entry) {
    const kit_tree *tree = context;
    if (kit_is_folder(tree, path)) {
        entry->name = path;
        entry->row = NULL;
        return true;
    }
    return treerows_find(&tree->view, path, entry);
}

static bool kit_list(void *context, core_str_t folder, treerows_cursor *cursor, treerows_entry *entry) {
    const kit_tree *tree = context;
    return treerows_list(&tree->view, folder, cursor, entry);
}

static bool kit_bytes(void *context, const treerows_row *row, core_str_t *bytes) {
    const kit_tree *tree = context;
    if (tree->hidden) return false;
    *bytes = tree->texts[row->content[0]];
    return true;
}

static const treerows_port g_port = {&g_tree, kit_find, kit_list, kit_bytes};

const treerows_port *shwrite_kit_port(void) {
    return &g_port;
}

shwrite_list *shwrite_kit_list(void) {
    return &g_list;
}

void shwrite_kit_open(void) {
    memset(&g_tree, 0, sizeof g_tree);
    g_tree.view.overlay = &g_tree.overlay;
}

bool shwrite_kit_set(const char *path, treerows_mode mode, const char *text) {
    if (g_tree.text_count >= KIT_TEXTS) return false;
    core_str_t slice = core_str_from_cstr(text);
    treerows_row row = {.size = mode == TREEROWS_REPOSITORY ? 0 : slice.len};
    row.mode = mode & UINT8_MAX;
    row.content[0] = g_tree.text_count;
    g_tree.texts[g_tree.text_count] = slice;
    g_tree.text_count++;
    return treerows_set(&g_tree.overlay, core_str_from_cstr(path), &row) == TREEROWS_SET;
}

bool shwrite_kit_folder(const char *path) {
    size_t len = strlen(path);
    if (g_tree.folder_count >= KIT_FOLDERS || len >= TREEROWS_PATH_ROOM) return false;
    memcpy(g_tree.folders[g_tree.folder_count], path, len + 1u);
    g_tree.folder_count++;
    return true;
}

void shwrite_kit_hide_contents(void) {
    g_tree.hidden = true;
}

bool shwrite_kit_usual(void) {
    shwrite_kit_open();
    return shwrite_kit_set("a.txt", TREEROWS_PLAIN, "one\ntwo\nthree\n") &&
           shwrite_kit_set("run.sh", TREEROWS_EXECUTABLE, "go\n") &&
           shwrite_kit_set("lib/one.c", TREEROWS_PLAIN, "int one;\n  int  two = 2;\nint one;\nint three;\n") &&
           shwrite_kit_set("lib/deep/two.c", TREEROWS_PLAIN, "two\n") &&
           shwrite_kit_set("no_end", TREEROWS_PLAIN, "a\nb") &&
           shwrite_kit_set("rows", TREEROWS_PLAIN, g_rows_text) &&
           shwrite_kit_set("way", TREEROWS_LINK, "lib") &&
           shwrite_kit_set("other", TREEROWS_REPOSITORY, "");
}

static bool no_duplicates(const shwrite_list *list) {
    for (size_t first = 0; first < list->count; first++) {
        for (size_t second = first + 1u; second < list->count; second++) {
            if (core_str_eq(list->changes[first].path, list->changes[second].path)) return false;
        }
    }
    return true;
}

static bool check_invariants(const uint8_t before[TREEROWS_DIGEST_BYTES]) {
    uint8_t after[TREEROWS_DIGEST_BYTES] = {0};
    if (!treerows_digest(&g_tree.view, after)) return false;
    if (memcmp(before, after, TREEROWS_DIGEST_BYTES) != 0) return false;
    if (g_state.answer != SHWRITE_DONE && g_list.count != 0) return false;
    if (g_state.said.length != 0 && g_state.said.text[g_state.said.length - 1u] != '\n') return false;
    return no_duplicates(&g_list);
}

static size_t split_words(const char *words) {
    core_str_t rest = core_str_from_cstr(words);
    core_str_t bar = {"|", 1};
    size_t count = 0;
    bool more = true;
    while (more && count < SHWRITE_KIT_WORDS) {
        more = core_str_split_once(rest, bar, &g_words[count], &rest);
        count++;
    }
    return count;
}

const shwrite_kit_state *shwrite_kit_ask_str(const char *words, core_str_t input) {
    uint8_t before[TREEROWS_DIGEST_BYTES] = {0};
    if (!treerows_digest(&g_tree.view, before)) abort();
    shwrite_call call = {
        .words = g_words,
        .count = split_words(words),
        .input = input,
        .place = {"/tree", 5},
        .tree = &g_port,
    };
    g_state.list = &g_list;
    g_state.answer = shwrite_run(&call, &g_list, &g_state.said);
    g_state.sound = check_invariants(before);
    return &g_state;
}

const shwrite_kit_state *shwrite_kit_ask(const char *words, const char *input) {
    return shwrite_kit_ask_str(words, core_str_from_cstr(input));
}

const shwrite_kit_state *shwrite_kit_store(const char *word, const shwrite_save *save) {
    uint8_t before[TREEROWS_DIGEST_BYTES] = {0};
    if (!treerows_digest(&g_tree.view, before)) abort();
    g_words[0] = core_str_from_cstr(word);
    shwrite_call call = {.words = g_words, .count = 1, .place = {"/tree", 5}, .tree = &g_port};
    g_state.list = &g_list;
    g_state.answer = shwrite_store(&call, save, &g_list, &g_state.said);
    g_state.sound = check_invariants(before);
    return &g_state;
}

const shwrite_change *shwrite_kit_find(const char *path) {
    core_str_t target = core_str_from_cstr(path);
    for (size_t index = 0; index < g_list.count; index++) {
        if (core_str_eq(g_list.changes[index].path, target)) return &g_list.changes[index];
    }
    return NULL;
}

static treerows_mode mode_of(uint8_t value) {
    if (value == TREEROWS_EXECUTABLE) return TREEROWS_EXECUTABLE;
    if (value == TREEROWS_LINK) return TREEROWS_LINK;
    if (value == TREEROWS_REPOSITORY) return TREEROWS_REPOSITORY;
    return value == TREEROWS_GONE ? TREEROWS_GONE : TREEROWS_PLAIN;
}

bool shwrite_kit_after(const char *path, core_str_t *out, treerows_mode *mode) {
    const shwrite_change *change = shwrite_kit_find(path);
    if (change != NULL) {
        if (change->kind == SHWRITE_GONE) return false;
        *out = change->content;
        *mode = change->mode;
        return true;
    }
    treerows_entry entry = {0};
    if (!treerows_find(&g_tree.view, core_str_from_cstr(path), &entry) || entry.row == NULL) return false;
    *out = g_tree.texts[entry.row->content[0]];
    *mode = mode_of(entry.row->mode);
    return true;
}
