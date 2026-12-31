#include "tools/machinewatch/src/mw_internal.h"
#include "tools/machinewatch/timerutil.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

typedef struct mw_rule_spec {
    const char *name;
    uint32_t count;
    bool at_least;
} mw_rule_spec;

static const mw_rule_spec RULES[] = {
    {"machine", 1, false}, {"state", 1, false},  {"also", 1, false},   {"floor", 2, false},
    {"held", 1, false},    {"late", 2, false},   {"spent", 1, false},  {"fine", 1, false},
    {"asked", 1, false},   {"answer", 1, false}, {"silent", 1, false}, {"quiet", 1, false},
    {"log", 1, false},     {"ask", 2, true},     {"look", 1, true},    {"from", 2, true}
};

static char rule_file_buf[MW_TEXT_ROOM];
static char rule_word_buf[MW_WORD_ROOM];
static core_str_t rule_words[MW_MAX_WORDS];

void mw_set_err(mw_settings *settings, const char *text) {
    if (settings->error[0] != '\0') return;
    (void)snprintf(settings->error, sizeof settings->error, "%s", text);
}

static bool rule_ok(core_str_t name, uint32_t given) {
    for (size_t idx = 0; idx < sizeof RULES / sizeof RULES[0]; idx++) {
        if (core_str_eq(name, core_str_from_cstr(RULES[idx].name))) {
            return RULES[idx].at_least ? given >= RULES[idx].count : given == RULES[idx].count;
        }
    }
    return false;
}

static bool stash_str(mw_settings *settings, core_str_t src, core_str_t *dst) {
    if (settings->storage_used + src.len + 1u > sizeof settings->storage) {
        mw_set_err(settings, "settings too large");
        return false;
    }
    char *place = settings->storage + settings->storage_used;
    if (src.len > 0u) memcpy(place, src.ptr, src.len);
    place[src.len] = '\0';
    settings->storage_used += src.len + 1u;
    *dst = (core_str_t){place, src.len};
    return true;
}

static bool add_row(mw_settings *settings, const timerutil_words *parsed, const char *base_name, uint32_t lineno) {
    if (parsed->count == 0u) return true;
    if (!rule_ok(parsed->items[0], parsed->count - 1u)) {
        (void)snprintf(settings->error, sizeof settings->error,
                       "%s, line %u: %.*s is no rule or has the wrong number of words",
                       base_name, lineno, (int)parsed->items[0].len, parsed->items[0].ptr);
        return false;
    }
    if (settings->row_count >= MW_MAX_ROWS || parsed->count - 1u > MW_MAX_WORDS) {
        mw_set_err(settings, "too many settings rows");
        return false;
    }
    mw_row *row = &settings->rows[settings->row_count++];
    if (!stash_str(settings, parsed->items[0], &row->name)) return false;
    for (uint32_t idx = 1; idx < parsed->count; idx++) {
        if (!stash_str(settings, parsed->items[idx], &row->args[idx - 1u])) return false;
    }
    row->arg_count = parsed->count - 1u;
    return true;
}

static bool parse_settings_line(mw_settings *settings, core_str_t line, const char *base_name, uint32_t lineno) {
    timerutil_words parsed = {rule_word_buf, sizeof rule_word_buf, 0, rule_words, MW_MAX_WORDS, 0};
    if (!timerutil_split_words(line, &parsed)) {
        mw_set_err(settings, "bad quoting in settings");
        return false;
    }
    return add_row(settings, &parsed, base_name, lineno);
}

static bool load_one_file(mw_settings *settings, const char *path) {
    size_t len = 0;
    if (!tk_read_text(path, rule_file_buf, sizeof rule_file_buf, &len)) {
        (void)snprintf(settings->error, sizeof settings->error, "cannot read %s", path);
        return false;
    }
    const char *slash = strrchr(path, '/');
    const char *base_name = slash != NULL ? slash + 1 : path;
    size_t start = 0;
    uint32_t lineno = 0;
    while (start < len) {
        const char *eol = memchr(rule_file_buf + start, '\n', len - start);
        size_t end = eol != NULL ? (size_t)(eol - rule_file_buf) : len;
        if (!parse_settings_line(settings, (core_str_t){rule_file_buf + start, end - start}, base_name, ++lineno)) {
            return false;
        }
        start = eol != NULL ? end + 1u : len;
    }
    return true;
}

static bool resolve_also_path(const char *parent, core_str_t arg, char *extra, size_t cap) {
    return (arg.len > 0u && arg.ptr[0] == '/') ? timerutil_copy_cstr(arg, extra, cap) : tk_join_path(parent, arg.ptr, extra, cap);
}

static bool load_also_files(mw_settings *settings, const char *main_path) {
    static char parent[MW_PATH_ROOM];
    static char extra[MW_PATH_ROOM];
    const char *slash = strrchr(main_path, '/');
    size_t plen = slash != NULL ? (size_t)(slash - main_path) : 0u;
    if (plen >= sizeof parent) return false;
    if (slash != NULL) memcpy(parent, main_path, plen);
    else parent[0] = '.';
    parent[slash != NULL ? plen : 1u] = '\0';
    uint32_t initial = settings->row_count;
    for (uint32_t idx = 0; idx < initial; idx++) {
        struct stat info;
        if (!core_str_eq(settings->rows[idx].name, core_str_from_cstr("also"))) continue;
        if (!resolve_also_path(parent, settings->rows[idx].args[0], extra, sizeof extra)) return false;
        if (stat(extra, &info) == 0 && !load_one_file(settings, extra)) return false;
    }
    return true;
}

static bool validate_numbers(mw_settings *settings) {
    static const char *const FIRST[] = {"held", "spent", "asked", "answer", "silent", "quiet"};
    double dummy = 0.0;
    for (uint32_t idx = 0; idx < settings->row_count; idx++) {
        const mw_row *row = &settings->rows[idx];
        int32_t arg_idx = (core_str_eq(row->name, core_str_from_cstr("floor")) || core_str_eq(row->name, core_str_from_cstr("late"))) ? 1 : -1;
        for (size_t pos = 0; arg_idx < 0 && pos < sizeof FIRST / sizeof FIRST[0]; pos++) {
            if (core_str_eq(row->name, core_str_from_cstr(FIRST[pos]))) arg_idx = 0;
        }
        if (arg_idx >= 0 && !timerutil_parse_f64(row->args[arg_idx], &dummy)) {
            (void)snprintf(settings->error, sizeof settings->error, "invalid number in rule %.*s", (int)row->name.len, row->name.ptr);
            return false;
        }
    }
    return true;
}

bool mw_settings_load(mw_settings *settings, const char *path) {
    memset(settings, 0, sizeof *settings);
    if (!load_one_file(settings, path) || !load_also_files(settings, path) || !validate_numbers(settings)) return false;
    core_str_t folder = mw_one(settings, "state");
    if (folder.ptr == NULL) {
        mw_set_err(settings, "the settings need a line state");
        return false;
    }
    if (!timerutil_expand_home(folder, getenv("HOME"), settings->state_dir, sizeof settings->state_dir)) {
        mw_set_err(settings, "invalid state path");
        return false;
    }
    if (!tk_mkdir_p(settings->state_dir, MW_FILE_MODE)) {
        mw_set_err(settings, "cannot create state directory");
        return false;
    }
    return true;
}

core_str_t mw_one(const mw_settings *settings, const char *name) {
    core_str_t found = {NULL, 0};
    core_str_t target = core_str_from_cstr(name);
    for (uint32_t idx = 0; idx < settings->row_count; idx++) {
        if (core_str_eq(settings->rows[idx].name, target)) found = settings->rows[idx].args[0];
    }
    return found;
}

double mw_one_f64(const mw_settings *settings, const char *name, double fallback) {
    core_str_t text = mw_one(settings, name);
    double value = fallback;
    if (text.ptr == NULL) return fallback;
    (void)timerutil_parse_f64(text, &value);
    return value;
}
