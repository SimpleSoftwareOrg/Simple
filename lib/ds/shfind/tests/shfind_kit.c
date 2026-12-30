#include <string.h>

#include "lib/ds/shfind/tests/shfind_golden.h"
#include "lib/ds/shfind/tests/shfind_kit.h"
#include "lib/sim/testfit/testfit.h"

enum { KIT_FILES = 64, KIT_TEXTS = 200, KIT_POOL = 4096, KIT_TURNS = 4000000 };

typedef struct kit_tree {
    treerows_row rows[KIT_FILES];
    char paths[KIT_POOL];
    core_str_t texts[KIT_TEXTS];
    uint8_t text_count;
    bool hidden;
    treerows_overlay overlay;
    treerows_view view;
} kit_tree;

static const char g_guard = 'Z';
static kit_tree g_tree;
static shfind_run g_run;
static linematch_memory g_memory;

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
    *bytes = tree->texts[row->content[0]];
    return true;
}

static const treerows_port g_port = {&g_tree, kit_find, kit_list, kit_bytes};

const treerows_port *shfind_kit_port(void) {
    return &g_port;
}

static treerows_row row_of(treerows_mode mode, core_str_t text) {
    treerows_row row = {.size = mode == TREEROWS_REPOSITORY ? 0 : text.len};
    row.mode = mode & UINT8_MAX;
    row.content[0] = g_tree.text_count;
    g_tree.texts[g_tree.text_count] = text;
    g_tree.text_count++;
    return row;
}

static bool add_file(treerows_base *base, const shfind_golden_file *file) {
    size_t length = strlen(file->path);
    treerows_row *row = &g_tree.rows[base->count];
    if (base->count == KIT_FILES || length > sizeof g_tree.paths - base->path_bytes) return false;
    *row = row_of(file->mode, (core_str_t){file->text, file->length});
    row->path_at = base->path_bytes;
    row->path_length = testfit_u8(length);
    memcpy(g_tree.paths + base->path_bytes, file->path, length);
    base->path_bytes += row->path_length;
    base->count++;
    return true;
}

bool shfind_kit_open(void) {
    treerows_base *base = &g_tree.view.base;
    memset(&g_tree, 0, sizeof g_tree);
    for (size_t index = 0; index < shfind_golden_file_count; index++) {
        if (!add_file(base, &shfind_golden_files[index])) return false;
    }
    base->rows = g_tree.rows;
    base->paths = g_tree.paths;
    g_tree.view.overlay = &g_tree.overlay;
    return treerows_base_sound(base);
}

bool shfind_kit_set(const char *path, treerows_mode mode, core_str_t text) {
    treerows_row row = row_of(mode, text);
    return treerows_set(&g_tree.overlay, core_str_from_cstr(path), &row) == TREEROWS_SET;
}

void shfind_kit_hide_contents(void) {
    g_tree.hidden = true;
}

static void begin(shfind_kit_said *said) {
    said->answer = SHFIND_MORE;
    said->exit_code = 0;
    said->turns = 0;
    said->over = false;
    said->output_length = 0;
    said->errors_length = 0;
}

static bool empty_text(shfind_text *text, char *into, size_t *length) {
    if (text->length > text->most || text->bytes[text->most] != g_guard) return false;
    if (text->length >= SHFIND_KIT_ROOM - *length) return false;
    memcpy(into + *length, text->bytes, text->length);
    *length += text->length;
    into[*length] = 0;
    text->length = 0;
    return true;
}

void shfind_kit_call(const shfind_call *call, size_t budget, size_t room, shfind_kit_said *said) {
    static char output_bytes[SHFIND_KIT_ROOM + 1];
    static char error_bytes[SHFIND_KIT_ROOM + 1];
    shfind_text output = {output_bytes, room, 0};
    shfind_text errors = {error_bytes, room, 0};
    begin(said);
    output_bytes[room] = g_guard;
    error_bytes[room] = g_guard;
    shfind_begin(&g_run, call);
    while ((said->answer == SHFIND_MORE || said->answer == SHFIND_FULL) && said->turns < KIT_TURNS) {
        said->answer = shfind_turn(&g_run, budget, &output, &errors);
        said->turns++;
        said->over = !empty_text(&output, said->output, &said->output_length) || !empty_text(&errors, said->errors, &said->errors_length);
        if (said->over) return;
    }
    said->exit_code = g_run.exit_code;
}

void shfind_kit_split(const char *line, core_str_t *words, shfind_call *call) {
    core_str_t rest = core_str_from_cstr(line);
    bool more = true;
    *call = (shfind_call){.words = words, .place = core_str_from_cstr("/tree"), .tree = &g_port, .memory = &g_memory};
    while (more && call->count < SHFIND_KIT_WORDS) {
        more = core_str_split_once(rest, core_str_from_cstr("~"), &words[call->count], &rest);
        call->count++;
    }
}

void shfind_kit_run(const shfind_kit_asked *asked, shfind_kit_said *said) {
    static core_str_t words[SHFIND_KIT_WORDS];
    shfind_call call = {0};
    shfind_kit_split(asked->words, words, &call);
    call.input = asked->input;
    call.has_input = asked->has_input;
    shfind_kit_call(&call, asked->budget, asked->room, said);
}

void shfind_kit_tree(const char *words, shfind_kit_said *said) {
    shfind_kit_asked asked = {words, {0}, false, SHFIND_KIT_WHOLE, SHFIND_KIT_ROOM};
    shfind_kit_run(&asked, said);
}

void shfind_kit_pipe(const char *words, core_str_t input, shfind_kit_said *said) {
    shfind_kit_asked asked = {words, input, true, SHFIND_KIT_WHOLE, SHFIND_KIT_ROOM};
    shfind_kit_run(&asked, said);
}
