#include "apps/factory/loop/change/loopchange.h"

#include <string.h>

#include "apps/factory/loop/read/looptext.h"

enum {
    LOOPCHANGE_SECONDS = 60,
    LOOPCHANGE_SAID = 200,
    LOOPCHANGE_ASKS_NOBODY = 0,
    LOOPCHANGE_ASKS_READERS = 10,
    LOOPCHANGE_ASKS_OWNER = 11,
    LOOPCHANGE_ASKS_JUDGE = 12
};

static const char loopchange_list[] = "tools/guard/files.tsv";
static const char *const loopchange_names[] = {
    [LOOPCHANGE_NOBODY] = "nobody", [LOOPCHANGE_READERS] = "readers", [LOOPCHANGE_OWNER] = "owner", [LOOPCHANGE_JUDGE] = "judge"};

const char *loopchange_who_name(loopchange_who who) {
    return loopchange_names[who];
}

static bool loopchange_fail(loopchange *change, const char *step, core_str_t said) {
    core_buf_t into;
    (void)core_buf_init(&into, change->trouble, sizeof change->trouble);
    looptext_put(&into, step);
    looptext_put(&into, ": ");
    core_buf_put_str(&into, looptext_head(looptext_cut(said, LOOPCHANGE_SAID), LOOPCHANGE_SAID));
    return false;
}

static bool loopchange_place(loopchange *change, const char *below, core_str_t path) {
    core_buf_t into;
    (void)core_buf_init(&into, change->place, sizeof change->place);
    looptext_put(&into, change->top);
    looptext_put(&into, below);
    core_buf_put_str(&into, path);
    return !core_buf_overflow(&into) || loopchange_fail(change, "a path is too long", path);
}

static void loopchange_git(loopchange *change, const char *words) {
    loopcommand *command = &change->command;
    loopcommand_begin(command, core_str_from_cstr("git"), LOOPCHANGE_SECONDS);
    loopcommand_add_words(command, "-c core.hooksPath=/dev/null");
    loopcommand_add_words(command, words);
    loopcommand_set(command, "PATH=", change->world->search_path);
    loopcommand_set(command, "HOME=", core_str_from_cstr(change->top));
    loopcommand_set(command, "GIT_DIR=", core_str_from_cstr(change->git));
    loopcommand_set(command, "GIT_CONFIG_NOSYSTEM=", core_str_from_cstr("1"));
    loopcommand_set(command, "GIT_CONFIG_GLOBAL=", core_str_from_cstr("/dev/null"));
    loopcommand_set(command, "GIT_TERMINAL_PROMPT=", core_str_from_cstr("0"));
    loopcommand_set(command, "LC_ALL=", core_str_from_cstr("C"));
}

static bool loopchange_run(loopchange *change, const char *step) {
    if (!loopcommand_run(change->world, &change->command, &change->answer)) return loopchange_fail(change, step, change->answer.err);
    return change->answer.code == 0 || loopchange_fail(change, step, change->answer.err);
}

static bool loopchange_drop(loopchange *change) {
    loopcommand_begin(&change->command, core_str_from_cstr("rm"), LOOPCHANGE_SECONDS);
    loopcommand_add_words(&change->command, "-rf --");
    loopcommand_add(&change->command, core_str_from_cstr(change->top));
    return loopchange_run(change, "rm");
}

static bool loopchange_lay(loopchange *change, core_str_t bytes) {
    const core_str_t place = core_str_from_cstr(change->place);
    return change->world->ops->lay(change->world->context, place, bytes) || loopchange_fail(change, "cannot write", place);
}

static bool loopchange_make(loopchange *change) {
    const core_str_t place = core_str_from_cstr(change->place);
    return change->world->ops->make(change->world->context, place) || loopchange_fail(change, "cannot make", place);
}

static bool loopchange_borrow(loopchange *change) {
    core_buf_t into;
    (void)core_buf_init(&into, change->lines, sizeof change->lines);
    core_buf_put_str(&into, change->conf->text[LOOPCONF_MIRROR]);
    looptext_put(&into, "/objects\n");
    return loopchange_place(change, "/git/objects/info/", core_str_from_cstr("alternates")) && loopchange_lay(change, core_buf_str(&into));
}

static bool loopchange_make_tree(loopchange *change) {
    core_str_t tree;
    loopchange_git(change, "init -q --bare");
    loopcommand_add(&change->command, core_str_from_cstr(change->git));
    if (!loopchange_run(change, "git init") || !loopchange_borrow(change)) return false;
    loopchange_git(change, "read-tree");
    loopcommand_add(&change->command, change->patch.base);
    if (!loopchange_run(change, "git read-tree")) return false;
    loopchange_git(change, "apply --cached --whitespace=nowarn -");
    change->command.input = change->patch.bytes;
    if (!loopchange_run(change, "git apply")) return false;
    loopchange_git(change, "write-tree");
    if (!loopchange_run(change, "git write-tree")) return false;
    tree = core_str_trim(change->answer.out);
    return (tree.len > 0 && looptext_copy(change->tree, sizeof change->tree, tree)) || loopchange_fail(change, "git write-tree", tree);
}

static bool loopchange_read_paths(loopchange *change) {
    loopchange_git(change, "diff-tree -r -z --no-renames --name-only");
    loopcommand_add(&change->command, change->patch.base);
    loopcommand_add(&change->command, core_str_from_cstr(change->tree));
    if (!loopchange_run(change, "git diff-tree")) return false;
    if (change->answer.out.len > sizeof change->paths) return loopchange_fail(change, "too many paths", change->answer.err);
    if (change->answer.out.len > 0) memcpy(change->paths, change->answer.out.ptr, change->answer.out.len);
    change->path_bytes = change->answer.out.len;
    return true;
}

static bool loopchange_next_path(core_str_t *paths, core_str_t *path) {
    if (paths->len == 0) return false;
    (void)core_str_split_once(*paths, (core_str_t){"", 1}, path, paths);
    return true;
}

static bool loopchange_lay_blob(loopchange *change, core_str_t name) {
    loopchange_git(change, "cat-file blob");
    loopcommand_add(&change->command, name);
    return loopchange_run(change, "git cat-file") && loopchange_lay(change, change->answer.out);
}

static bool loopchange_list_path(loopchange *change, core_str_t tree, core_str_t path) {
    loopchange_git(change, "ls-tree -z");
    loopcommand_add(&change->command, tree);
    loopcommand_add_words(&change->command, "--");
    loopcommand_add(&change->command, path);
    return loopchange_run(change, "git ls-tree");
}

static bool loopchange_lay_side(loopchange *change, const char *below, core_str_t tree, core_str_t path) {
    core_str_t mode;
    core_str_t kind;
    core_str_t name;
    if (!loopchange_list_path(change, tree, path)) return false;
    if (change->answer.out.len == 0) return true;
    (void)core_str_split_once(change->answer.out, core_str_from_cstr("\t"), &name, NULL);
    (void)core_str_split_once(name, core_str_from_cstr(" "), &mode, &name);
    (void)core_str_split_once(name, core_str_from_cstr(" "), &kind, &name);
    if (!loopchange_place(change, below, path)) return false;
    if (tree.ptr != change->tree && looptext_is(path, loopchange_list)) change->listed = true;
    if (looptext_is(mode, "120000") || !looptext_is(kind, "blob")) return loopchange_make(change);
    return loopchange_lay_blob(change, name);
}

static bool loopchange_lay_both(loopchange *change, core_str_t path) {
    return loopchange_lay_side(change, "/old/", change->patch.base, path)
           && loopchange_lay_side(change, "/new/", core_str_from_cstr(change->tree), path);
}

static bool loopchange_lay_own_list(loopchange *change) {
    core_buf_t into;
    const core_str_t own = change->conf->text[LOOPCONF_GUARD_LIST];
    if (change->listed) return true;
    (void)core_buf_init(&into, change->lines, sizeof change->lines);
    if (!change->world->ops->read(change->world->context, own, &into)) return loopchange_fail(change, "cannot read", own);
    return loopchange_place(change, "/old/", core_str_from_cstr(loopchange_list)) && loopchange_lay(change, core_buf_str(&into));
}

static bool loopchange_lay_paths(loopchange *change) {
    core_str_t paths = {change->paths, change->path_bytes};
    core_str_t path;
    change->listed = false;
    if (!loopchange_place(change, "/old", core_str_from_cstr("")) || !loopchange_make(change)) return false;
    if (!loopchange_place(change, "/new", core_str_from_cstr("")) || !loopchange_make(change)) return false;
    if (!loopchange_lay_both(change, core_str_from_cstr(loopchange_list))) return false;
    while (loopchange_next_path(&paths, &path)) {
        if (!looptext_is(path, loopchange_list) && !loopchange_lay_both(change, path)) return false;
    }
    return loopchange_lay_own_list(change);
}

static bool loopchange_lay_changed(loopchange *change) {
    for (size_t index = 0; index < change->path_bytes; index++) {
        change->lines[index] = change->paths[index];
        if (change->lines[index] == '\0') change->lines[index] = '\n';
    }
    return loopchange_place(change, "/changed", core_str_from_cstr(""))
           && loopchange_lay(change, (core_str_t){change->lines, change->path_bytes});
}

static void loopchange_keep_why(loopchange *change, core_str_t line) {
    char *into = change->why[change->whys];
    looptext_fit(into, LOOPCHANGE_WHY_BYTES, line);
    for (size_t index = 0; into[index] != '\0'; index++) {
        if (into[index] == '\t') into[index] = ' ';
    }
    change->whys++;
}

static void loopchange_read_why(loopchange *change) {
    core_str_t out = change->answer.out;
    core_str_t line;
    change->whys = 0;
    while (change->whys < LOOPCHANGE_WHYS && looptext_line(&out, &line)) {
        if (!looptext_begins(line, "answer") && !looptext_begins(line, "nobody")) loopchange_keep_why(change, line);
    }
    if (change->whys == 0) loopchange_keep_why(change, looptext_cut(core_str_trim(change->answer.err), LOOPCHANGE_SAID));
}

static bool loopchange_who_of(int32_t code, loopchange_who *who) {
    switch (code) {
        case LOOPCHANGE_ASKS_NOBODY: *who = LOOPCHANGE_NOBODY; return true;
        case LOOPCHANGE_ASKS_READERS: *who = LOOPCHANGE_READERS; return true;
        case LOOPCHANGE_ASKS_OWNER: *who = LOOPCHANGE_OWNER; return true;
        case LOOPCHANGE_ASKS_JUDGE: *who = LOOPCHANGE_JUDGE; return true;
        default: return false;
    }
}

static bool loopchange_guard(loopchange *change) {
    loopcommand *command = &change->command;
    const core_str_t top = core_str_from_cstr(change->top);
    loopcommand_begin(command, change->conf->text[LOOPCONF_GUARD], LOOPCHANGE_SECONDS);
    loopcommand_add_pair(command, top, core_str_from_cstr("/old"));
    loopcommand_add_pair(command, top, core_str_from_cstr("/new"));
    loopcommand_add_words(command, "--changed");
    loopcommand_add_pair(command, top, core_str_from_cstr("/changed"));
    if (!loopcommand_run(change->world, command, &change->answer)) return loopchange_fail(change, "guard", change->answer.err);
    if (!looptext_whole(change->answer.out)) return loopchange_fail(change, "guard", core_str_from_cstr("its answer is not text"));
    if (!loopchange_who_of(change->answer.code, &change->who)) return loopchange_fail(change, "guard gives no answer", core_str_trim(change->answer.err));
    loopchange_read_why(change);
    return true;
}

static bool loopchange_begin(loopchange *change) {
    core_buf_t top;
    core_buf_t git;
    (void)core_buf_init(&top, change->top, sizeof change->top);
    (void)core_buf_init(&git, change->git, sizeof change->git);
    core_buf_put_str(&top, change->conf->text[LOOPCONF_WORK]);
    looptext_put(&top, "/change.loop");
    core_buf_put_str(&git, core_buf_str(&top));
    looptext_put(&git, "/git");
    if (core_buf_overflow(&git)) return loopchange_fail(change, "the path is too long", change->conf->text[LOOPCONF_WORK]);
    return loopchange_drop(change) && loopchange_place(change, "", core_str_from_cstr("")) && loopchange_make(change);
}

bool loopchange_look(loopchange *change, const loopchange_patch *patch) {
    bool good;
    change->patch = *patch;
    change->who = LOOPCHANGE_OWNER;
    change->whys = 0;
    good = loopchange_begin(change) && loopchange_make_tree(change) && loopchange_read_paths(change) && loopchange_lay_paths(change)
           && loopchange_lay_changed(change) && loopchange_guard(change);
    return loopchange_drop(change) && good;
}
