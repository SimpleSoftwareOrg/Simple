#include "tools/guard/tests/guard_kit.h"

#include <errno.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "lib/base/core/buf.h"

enum { PLACE_BYTES = 4096, SAID_BYTES = 1048576, EDIT_BYTES = 65536 };

const char guard_kit_list[] = "shut.tsv\tlines_shut\nopen.tsv\tlines_open\ntools/box\tsealed\ngate\tjudge\n";

static guard_work g_work;
static uint32_t g_case;
static bool g_deaf;
static char g_base[PLACE_BYTES];
static char g_places[GUARD_KIT_SIDES][PLACE_BYTES];
static char g_said[2][SAID_BYTES];
static core_buf_t g_out;
static core_buf_t g_err;
static char g_edited[EDIT_BYTES];

static bool make_folders(char *path) {
    for (char *slash = strchr(path + 1, '/'); slash != NULL; slash = strchr(slash + 1, '/')) {
        bool made;
        *slash = '\0';
        made = mkdir(path, 0700) == 0 || errno == EEXIST;
        *slash = '/';
        if (!made) return false;
    }
    return true;
}

const char *guard_kit_place(guard_kit_side side, const char *path) {
    core_buf_t place;
    (void)core_buf_init(&place, g_places[side], sizeof g_places[side]);
    core_buf_put_str(&place, core_str_from_cstr(g_base));
    core_buf_put_str(&place, core_str_from_cstr(side == GUARD_KIT_OLD ? "/old/" : "/new/"));
    core_buf_put_str(&place, core_str_from_cstr(path));
    return make_folders(g_places[side]) ? g_places[side] : "";
}

static bool write_file(const char *path, const char *text) {
    FILE *file = fopen(path, "wb");
    bool written;
    if (file == NULL) return false;
    written = fputs(text, file) != EOF;
    return fclose(file) == 0 && written;
}

bool guard_kit_put(guard_kit_side side, const char *path, const char *text) {
    return write_file(guard_kit_place(side, path), text);
}

bool guard_kit_both(const char *path, const char *before, const char *after) {
    return guard_kit_put(GUARD_KIT_OLD, path, before) && guard_kit_put(GUARD_KIT_NEW, path, after);
}

bool guard_kit_begin(const char *list) {
    const char *home = getenv("TMPDIR");
    core_buf_t base;
    (void)core_buf_init(&base, g_base, sizeof g_base);
    core_buf_put_str(&base, core_str_from_cstr(home == NULL ? "/tmp" : home));
    core_buf_put_str(&base, core_str_from_cstr("/guard_case_"));
    core_buf_put_u64(&base, g_case++);
    if (guard_kit_place(GUARD_KIT_OLD, "") == NULL || guard_kit_place(GUARD_KIT_NEW, "") == NULL) return false;
    return list == NULL || guard_kit_both(guard_list_path, list, list);
}

static bool keep_line(void *context, core_str_t text) {
    core_buf_put_str(context, text);
    core_buf_put_char(context, '\n');
    return !(g_deaf && context == &g_out) && !core_buf_overflow(context);
}

void guard_kit_deaf(bool deaf) {
    g_deaf = deaf;
}

guard_work *guard_kit_work(void) {
    return &g_work;
}

int32_t guard_kit_words(int32_t count, char *const *words) {
    const guard_sinks sinks = {.out = {&g_out, keep_line}, .err = {&g_err, keep_line}};
    (void)core_buf_init(&g_out, g_said[0], sizeof g_said[0]);
    (void)core_buf_init(&g_err, g_said[1], sizeof g_said[1]);
    return guard_run(&g_work, count, words, &sinks);
}

int32_t guard_kit_run(const char *paths) {
    static char program[] = "guard";
    static char option[] = "--changed";
    static char list[PLACE_BYTES];
    char *words[] = {program, g_places[GUARD_KIT_OLD], g_places[GUARD_KIT_NEW], option, list};
    core_buf_t place;
    (void)core_buf_init(&place, list, sizeof list);
    core_buf_put_str(&place, core_str_from_cstr(g_base));
    core_buf_put_str(&place, core_str_from_cstr("/changed"));
    if (!write_file(list, paths)) return -1;
    (void)guard_kit_place(GUARD_KIT_OLD, "");
    (void)guard_kit_place(GUARD_KIT_NEW, "");
    return guard_kit_words(5, words);
}

int32_t guard_kit_edited(const guard_kit_edit *edit) {
    core_buf_t text;
    core_str_t head;
    core_str_t tail;
    if (!core_str_split_once(core_str_from_cstr(edit->text), core_str_from_cstr(edit->from), &head, &tail)) return -1;
    (void)core_buf_init(&text, g_edited, sizeof g_edited);
    core_buf_put_str(&text, head);
    core_buf_put_str(&text, core_str_from_cstr(edit->into));
    core_buf_put_str(&text, tail);
    if (core_buf_overflow(&text) || !guard_kit_both(edit->path, edit->text, g_edited)) return -1;
    (void)core_buf_init(&text, g_edited, sizeof g_edited);
    core_buf_put_str(&text, core_str_from_cstr(edit->path));
    core_buf_put_char(&text, '\n');
    return guard_kit_run(g_edited);
}

bool guard_kit_out(const char *text) {
    return strstr(g_said[0], text) != NULL;
}

bool guard_kit_err(const char *text) {
    return strstr(g_said[1], text) != NULL;
}

const char *guard_kit_named(const char *list, const char *ending) {
    static char path[PLACE_BYTES];
    core_str_t rest = core_str_from_cstr(list);
    core_str_t line;
    while (core_str_split_once(rest, (core_str_t){"\n", 1}, &line, &rest)) {
        core_buf_t name;
        core_str_t head;
        if (!core_str_split_once(line, core_str_from_cstr(ending), &head, &line) || line.len == 0 || line.ptr[0] != '\t') continue;
        (void)core_buf_init(&name, path, sizeof path);
        core_buf_put_str(&name, head);
        core_buf_put_str(&name, core_str_from_cstr(ending));
        return path;
    }
    return "not in the list";
}
