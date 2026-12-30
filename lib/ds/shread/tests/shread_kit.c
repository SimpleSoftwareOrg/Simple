#include <string.h>

#include "lib/ds/shread/tests/shread_golden.h"
#include "lib/ds/shread/tests/shread_kit.h"
#include "lib/sim/testfit/testfit.h"

enum { KIT_FILES = 64, KIT_TEXTS = 200, KIT_POOL = 4096, KIT_TURNS = 4000000 };

typedef struct kit_tree {
    treerows_row rows[KIT_FILES];
    char paths[KIT_POOL];
    const char *texts[KIT_TEXTS];
    uint8_t text_count;
    bool hidden;
    treerows_overlay overlay;
    treerows_view view;
} kit_tree;

static const char g_guard = 'Z';
static kit_tree g_tree;
static shread_run g_run;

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
    if (tree->hidden) return false;
    *bytes = core_str_from_cstr(tree->texts[row->content[0]]);
    return true;
}

static const treerows_port g_port = {&g_tree, kit_find, kit_list, kit_bytes};

const treerows_port *shread_kit_port(void) {
    return &g_port;
}

static treerows_row row_of(treerows_mode mode, const char *text) {
    treerows_row row = {.size = mode == TREEROWS_REPOSITORY ? 0 : strlen(text)};
    row.mode = mode & UINT8_MAX;
    row.content[0] = g_tree.text_count;
    g_tree.texts[g_tree.text_count] = text;
    g_tree.text_count++;
    return row;
}

static bool add_file(treerows_base *base, const shread_golden_file *file) {
    size_t length = strlen(file->path);
    treerows_row *row = &g_tree.rows[base->count];
    if (base->count == KIT_FILES || length > sizeof g_tree.paths - base->path_bytes) return false;
    *row = row_of(file->mode, file->text);
    row->path_at = base->path_bytes;
    row->path_length = testfit_u8(length);
    memcpy(g_tree.paths + base->path_bytes, file->path, length);
    base->path_bytes += row->path_length;
    base->count++;
    return true;
}

bool shread_kit_open(void) {
    treerows_base *base = &g_tree.view.base;
    memset(&g_tree, 0, sizeof g_tree);
    for (size_t index = 0; index < shread_golden_file_count; index++) {
        if (!add_file(base, &shread_golden_files[index])) return false;
    }
    base->rows = g_tree.rows;
    base->paths = g_tree.paths;
    g_tree.view.overlay = &g_tree.overlay;
    return treerows_base_sound(base);
}

bool shread_kit_set(const char *path, treerows_mode mode, const char *text) {
    treerows_row row = row_of(mode, text);
    return treerows_set(&g_tree.overlay, core_str_from_cstr(path), &row) == TREEROWS_SET;
}

void shread_kit_hide_contents(void) {
    g_tree.hidden = true;
}

static void begin(shread_kit_said *said) {
    said->answer = SHREAD_MORE;
    said->exit_code = 0;
    said->turns = 0;
    said->over = false;
    said->output_length = 0;
    said->errors_length = 0;
}

static bool empty_text(shread_text *text, char *into, size_t *length) {
    if (text->length > text->most || text->bytes[text->most] != g_guard) return false;
    if (text->length >= SHREAD_KIT_ROOM - *length) return false;
    memcpy(into + *length, text->bytes, text->length);
    *length += text->length;
    into[*length] = 0;
    text->length = 0;
    return true;
}

void shread_kit_call(const shread_call *call, size_t budget, size_t room, shread_kit_said *said) {
    static char output_bytes[SHREAD_KIT_ROOM + 1];
    static char error_bytes[SHREAD_KIT_ROOM + 1];
    shread_text output = {output_bytes, room, 0};
    shread_text errors = {error_bytes, room, 0};
    begin(said);
    output_bytes[room] = g_guard;
    error_bytes[room] = g_guard;
    shread_begin(&g_run, call);
    while ((said->answer == SHREAD_MORE || said->answer == SHREAD_FULL) && said->turns < KIT_TURNS) {
        said->answer = shread_turn(&g_run, budget, &output, &errors);
        said->turns++;
        said->over = !empty_text(&output, said->output, &said->output_length) || !empty_text(&errors, said->errors, &said->errors_length);
        if (said->over) return;
    }
    said->exit_code = g_run.exit_code;
}

void shread_kit_run(const shread_kit_asked *asked, shread_kit_said *said) {
    static core_str_t words[SHREAD_KIT_WORDS];
    core_str_t rest = core_str_from_cstr(asked->words);
    core_str_t bar = {"|", 1};
    shread_call call = {.words = words, .input = asked->input, .place = {"/tree", 5}, .tree = &g_port, .input_is_file = asked->input_is_file};
    bool more = true;
    while (more && call.count < SHREAD_KIT_WORDS) {
        more = core_str_split_once(rest, bar, &words[call.count], &rest);
        call.count++;
    }
    shread_kit_call(&call, asked->budget, asked->room, said);
}
