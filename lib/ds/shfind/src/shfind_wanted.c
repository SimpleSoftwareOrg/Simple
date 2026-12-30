#include "lib/ds/shfind/src/shfind_internal.h"

typedef enum verdict {VERDICT_NONE = 0, VERDICT_WANTED, VERDICT_LEFT_OUT} verdict;

typedef struct glob_name {
    uint32_t type;
    const char *glob;
} glob_name;

typedef struct type_name {
    uint32_t type;
    const char *name;
} type_name;

static const type_name g_types[] = {{1, "c"}, {2, "py"}, {4, "md"}, {8, "sh"}};

static const glob_name g_typed[] = {{1, "*.[chH]"}, {1, "*.[chH].in"}, {1, "*.cats"}, {2, "*.py"}, {2, "*.pyi"}, {4, "*.markdown"},
    {4, "*.md"}, {4, "*.mdown"}, {4, "*.mdwn"}, {4, "*.mdx"}, {4, "*.mkd"}, {4, "*.mkdn"}, {8, "*.bash"}, {8, "*.bashrc"},
    {8, "*.csh"}, {8, "*.cshrc"}, {8, "*.env"}, {8, "*.ksh"}, {8, "*.kshrc"}, {8, "*.sh"}, {8, "*.tcsh"}, {8, "*.zsh"}, {8, ".bash_login"},
    {8, ".bash_logout"}, {8, ".bash_profile"}, {8, ".bashrc"}, {8, ".cshrc"}, {8, ".kshrc"}, {8, ".login"}, {8, ".logout"},
    {8, ".profile"}, {8, ".tcshrc"}, {8, ".zlogin"}, {8, ".zlogout"}, {8, ".zprofile"}, {8, ".zshenv"}, {8, ".zshrc"},
    {8, "bash_login"}, {8, "bash_logout"}, {8, "bash_profile"}, {8, "bashrc"}, {8, "profile"}, {8, "zlogin"}, {8, "zlogout"},
    {8, "zprofile"}, {8, "zshenv"}, {8, "zshrc"}};

bool shfind_type_of(core_str_t name, uint32_t *type) {
    for (size_t index = 0; index < sizeof g_types / sizeof g_types[0]; index++) {
        if (!shfind_is(name, g_types[index].name)) continue;
        *type = g_types[index].type;
        return true;
    }
    return false;
}

static bool is_typed(uint32_t types, core_str_t name) {
    for (size_t index = 0; index < sizeof g_typed / sizeof g_typed[0]; index++) {
        if ((types & g_typed[index].type) != 0 && shfind_glob_match(core_str_from_cstr(g_typed[index].glob), name)) return true;
    }
    return false;
}

enum { THIS_FOLDER = sizeof "./" - 1 };

static core_str_t without_place(const shfind_run *run, core_str_t path) {
    core_str_t place = run->call.place;
    if (core_str_starts_with(path, core_str_from_cstr("./"))) return shfind_behind(path, THIS_FOLDER);
    if (place.len == 0 || !core_str_starts_with(path, place)) return path;
    path = shfind_behind(path, place.len);
    return path.len != 0 && path.ptr[0] == '/' ? shfind_behind(path, 1) : path;
}

static bool matches(core_str_t glob, core_str_t path, bool folder) {
    if (glob.ptr[0] == '!') glob = shfind_behind(glob, 1);
    if (glob.ptr[glob.len - 1u] == '/') {
        if (!folder) return false;
        glob.len--;
    }
    return shfind_glob_match_path(glob, path);
}

static verdict judge_globs(const shfind_run *run, core_str_t path, bool folder) {
    const shfind_options *options = &run->options;
    bool wants = false;
    path = without_place(run, path);
    for (size_t index = options->glob_count; index > 0; index--) {
        core_str_t glob = options->globs[index - 1u].text;
        bool out = glob.ptr[0] == '!';
        wants = wants || !out;
        if (matches(glob, path, folder)) return out ? VERDICT_LEFT_OUT : VERDICT_WANTED;
    }
    return wants && !folder ? VERDICT_LEFT_OUT : VERDICT_NONE;
}

static bool wanted_by_ripgrep(const shfind_run *run, core_str_t path, bool folder) {
    core_str_t base = shfind_base(path);
    verdict said = judge_globs(run, path, folder);
    if (said != VERDICT_NONE) return said == VERDICT_WANTED;
    if (run->options.types != 0 && !folder) return is_typed(run->options.types, base);
    return base.ptr[0] != '.';
}

static bool match_deeper(core_str_t glob, core_str_t name) {
    for (size_t index = 0; index + 1u < name.len; index++) {
        if (name.ptr[index] == '/' && name.ptr[index + 1u] != '/' && shfind_glob_match(glob, shfind_behind(name, index + 1u))) return true;
    }
    return false;
}

static bool wanted_by_grep(const shfind_run *run, core_str_t name, bool folder, bool named) {
    const shfind_options *options = &run->options;
    char first = 'X';
    for (size_t index = options->glob_count; index > 0; index--) {
        shfind_glob glob = options->globs[index - 1u];
        if ((glob.letter == 'D') != folder) continue;
        if (shfind_glob_match(glob.text, name) || (named && match_deeper(glob.text, name))) return glob.letter == 'I';
        first = glob.letter;
    }
    return first != 'I';
}

bool shfind_wanted_named(const shfind_run *run, core_str_t name, bool folder) {
    return run->ripgrep || wanted_by_grep(run, name, folder, true);
}

bool shfind_wanted_below(const shfind_run *run, core_str_t name, bool folder) {
    return run->ripgrep ? wanted_by_ripgrep(run, name, folder) : wanted_by_grep(run, shfind_base(name), folder, false);
}
