#include "lib/fmt/includes/tests/includes_kit.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"

enum { KIT_SHOWN = 4096, KIT_TEXT = 1024 };

static const char g_letters[] = "-QAUSEBC";
static const char *const g_codes[] = {"", "full: ", "large: ", "zero: ", "gone: "};
static const core_str_t g_roots[] = {{"", 0}, {"gate", 4}};

static includes_row g_rows[INCLUDES_ROWS];
static includes_needs g_needs;
static const includes_kit_file *g_files;
static char g_shown[KIT_SHOWN];
static char g_text[KIT_TEXT];

static void put(core_buf_t *into, const char *text) {
    core_buf_put_str(into, core_str_from_cstr(text));
}

const char *includes_kit_show(core_str_t text, uint32_t room) {
    includes_answer answer = includes_read(text, g_rows, room);
    core_buf_t into;
    if (!core_buf_init(&into, g_shown, sizeof g_shown)) return "no buffer";
    put(&into, g_codes[answer.code]);
    for (uint32_t index = 0; index < answer.count; index++) {
        put(&into, index == 0 ? "" : ", ");
        core_buf_put_char(&into, g_letters[g_rows[index].kind]);
        core_buf_put_u64(&into, g_rows[index].line);
        core_buf_put_char(&into, ' ');
        core_buf_put_str(&into, g_rows[index].name);
    }
    return core_buf_cstr(&into);
}

static const char *text_of(void *context, core_str_t path) {
    const includes_kit_file *const *files = context;
    for (const includes_kit_file *file = *files; file->path != NULL; file++) {
        if (core_str_eq(core_str_from_cstr(file->path), path)) return file->text;
    }
    return NULL;
}

static bool kit_has(void *context, core_str_t path) {
    return text_of(context, path) != NULL;
}

static bool kit_read(void *context, core_str_t path, core_str_t *text) {
    const char *found = text_of(context, path);
    size_t length = found != NULL ? strlen(found) : sizeof g_text;
    if (length >= sizeof g_text) return false;
    memset(g_text, '~', sizeof g_text);
    memcpy(g_text, found, length);
    *text = (core_str_t){g_text, length};
    return true;
}

includes_port includes_kit_port(const includes_kit_file *files) {
    g_files = files;
    return (includes_port){.context = &g_files, .has = kit_has, .read = kit_read, .roots = g_roots, .root_count = 2};
}

static void put_file(core_buf_t *into, uint32_t index) {
    const includes_file *file = &g_needs.files[index];
    core_buf_put_u64(into, index);
    core_buf_put_char(into, ' ');
    core_buf_put_str(into, (core_str_t){g_needs.names + file->name_at, file->name_length});
    put(into, " from ");
    core_buf_put_u64(into, file->from);
    core_buf_put_char(into, ':');
    core_buf_put_u64(into, file->line);
    put(into, file->there ? "" : " away");
    if (file->unsafe != INCLUDES_NOTHING) {
        core_buf_put_char(into, ' ');
        core_buf_put_char(into, g_letters[file->unsafe]);
        core_buf_put_u64(into, file->unsafe_line);
    }
    core_buf_put_char(into, '\n');
}

const char *includes_kit_closure(const includes_port *port, const char *start) {
    includes_answer answer = includes_closure(port, core_str_from_cstr(start), &g_needs);
    core_buf_t into;
    if (!core_buf_init(&into, g_shown, sizeof g_shown)) return "no buffer";
    put(&into, g_codes[answer.code]);
    for (uint32_t index = 0; index < answer.count; index++) put_file(&into, index);
    return core_buf_cstr(&into);
}
