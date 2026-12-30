#include <string.h>

#include "lib/ds/shtext/tests/shtext_golden.h"
#include "lib/ds/shtext/tests/shtext_kit.h"
#include "lib/sim/testfit/testfit.h"

enum {
    KIT_FILES = 64,
    KIT_TEXTS = 200,
    KIT_POOL = 4096,
    KIT_TURNS = 10000000,
    KIT_POISON = 0xAA
};

typedef struct kit_tree {
    treerows_row rows[KIT_FILES];
    char paths[KIT_POOL];
    const char *texts[KIT_TEXTS];
    uint8_t text_count;
    treerows_overlay overlay;
    treerows_view view;
} kit_tree;

static const char g_guard = 'Z';
static kit_tree g_tree;
static shtext_memory g_memory;
static linematch_memory g_matcher;
static shtext_run g_run;
static char g_pending[SHTEXT_KIT_ROOM];
static char g_output_bytes[SHTEXT_KIT_ROOM + 1];
static char g_error_bytes[SHTEXT_KIT_ROOM + 1];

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
    *bytes = core_str_from_cstr(tree->texts[row->content[0]]);
    return true;
}

static const treerows_port g_port = {&g_tree, kit_find, kit_list, kit_bytes};

const treerows_port *shtext_kit_port(void) {
    return &g_port;
}

shtext_memory *shtext_kit_memory(void) {
    return &g_memory;
}

linematch_memory *shtext_kit_matcher(void) {
    return &g_matcher;
}

static treerows_row row_of(treerows_mode mode, const char *text) {
    treerows_row row = {.size = mode == TREEROWS_REPOSITORY ? 0 : strlen(text)};
    row.mode = mode & UINT8_MAX;
    row.content[0] = g_tree.text_count;
    g_tree.texts[g_tree.text_count] = text;
    g_tree.text_count++;
    return row;
}

static bool add_file(treerows_base *base, const shtext_golden_file *file) {
    size_t length = strlen(file->path);
    treerows_row *row = &g_tree.rows[base->count];
    if (base->count == KIT_FILES || length > sizeof g_tree.paths - base->path_bytes) return false;
    *row = row_of(TREEROWS_PLAIN, file->text);
    row->path_at = base->path_bytes;
    row->path_length = testfit_u8(length);
    memcpy(g_tree.paths + base->path_bytes, file->path, length);
    base->path_bytes += row->path_length;
    base->count++;
    return true;
}

bool shtext_kit_open(void) {
    treerows_base *base = &g_tree.view.base;
    memset(&g_tree, 0, sizeof g_tree);
    for (size_t index = 0; index < shtext_golden_file_count; index++) {
        if (!add_file(base, &shtext_golden_files[index])) return false;
    }
    base->rows = g_tree.rows;
    base->paths = g_tree.paths;
    g_tree.view.overlay = &g_tree.overlay;
    return treerows_base_sound(base);
}

bool shtext_kit_set(const char *path, treerows_mode mode, const char *text) {
    treerows_row row = row_of(mode, text);
    return treerows_set(&g_tree.overlay, core_str_from_cstr(path), &row) == TREEROWS_SET;
}

static void reset_said(shtext_kit_said *said) {
    said->answer = SHTEXT_MORE;
    said->exit_code = 0;
    said->turns = 0;
    said->files = 0;
    memset(said->counts, 0, sizeof said->counts);
    said->over = false;
    said->output_length = 0;
    said->errors_length = 0;
    said->output[0] = 0;
    said->errors[0] = 0;
}

static bool append_into(char *into, size_t *length, core_str_t text) {
    if (text.len >= SHTEXT_KIT_ROOM - *length) return false;
    if (text.len != 0) memcpy(into + *length, text.ptr, text.len);
    *length += text.len;
    into[*length] = 0;
    return true;
}

static bool drain(shtext_text *text, char *into, size_t *length) {
    if (text->length > text->most || text->bytes[text->most] != g_guard) return false;
    bool ok = append_into(into, length, (core_str_t){text->bytes, text->length});
    text->length = 0;
    return ok;
}

static bool take_file(shtext_kit_said *said, size_t *pending_length) {
    shtext_counts counts = g_run.counts;
    core_str_t path = g_memory.files[g_run.file].path;
    said->counts[said->files % SHTEXT_KIT_FILES] = counts;
    said->files++;
    if (counts.replaced + counts.deleted + counts.added != 0) {
        if (!append_into(said->output, &said->output_length, core_str_from_cstr("=== "))) return false;
        if (!append_into(said->output, &said->output_length, path)) return false;
        if (!append_into(said->output, &said->output_length, core_str_from_cstr("\n"))) return false;
        if (!append_into(said->output, &said->output_length, (core_str_t){g_pending, *pending_length})) return false;
    }
    *pending_length = 0;
    return true;
}

static bool keep_going(shtext_answer answer) {
    return answer == SHTEXT_MORE || answer == SHTEXT_FULL || answer == SHTEXT_FILE;
}

static void start_call(const shtext_call *call, size_t room, shtext_kit_said *said) {
    reset_said(said);
    memset(call->memory->spaces, KIT_POISON, sizeof call->memory->spaces);
    g_output_bytes[room] = g_guard;
    g_error_bytes[room] = g_guard;
    shtext_begin(&g_run, call);
}

void shtext_kit_call(const shtext_call *call, size_t budget, size_t room, shtext_kit_said *said) {
    shtext_text output = {g_output_bytes, room, 0};
    shtext_text errors = {g_error_bytes, room, 0};
    size_t pending_length = 0;
    start_call(call, room, said);
    while (keep_going(said->answer) && said->turns < KIT_TURNS) {
        said->answer = shtext_turn(&g_run, budget, &output, &errors);
        said->turns++;
        said->over = !drain(&output, g_pending, &pending_length) || !drain(&errors, said->errors, &said->errors_length);
        if (!said->over && said->answer == SHTEXT_FILE) said->over = !take_file(said, &pending_length);
        if (said->over) return;
    }
    if (said->answer == SHTEXT_DONE && pending_length != 0) {
        said->over = !append_into(said->output, &said->output_length, (core_str_t){g_pending, pending_length});
    }
    said->exit_code = g_run.exit_code;
}

void shtext_kit_run(const shtext_kit_asked *asked, shtext_kit_said *said) {
    static core_str_t words[SHTEXT_KIT_WORDS];
    core_str_t rest = core_str_from_cstr(asked->words);
    core_str_t sep = {"\037", 1};
    shtext_call call = {
        .words = words,
        .input = asked->input,
        .place = {"/tree", 5},
        .tree = &g_port,
        .memory = &g_memory,
        .matcher = &g_matcher,
    };
    bool more = true;
    while (more && call.count < SHTEXT_KIT_WORDS) {
        more = core_str_split_once(rest, sep, &words[call.count], &rest);
        call.count++;
    }
    shtext_kit_call(&call, asked->budget, asked->room, said);
}
