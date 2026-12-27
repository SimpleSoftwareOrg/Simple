#include "apps/factory/loop/box/loopbox.h"
#include "apps/factory/loop/read/looptext.h"

enum { LOOPBOX_SECONDS = 60, LOOPBOX_TROUBLE_SAID = 200, LOOPBOX_LINE_SAID = 400, LOOPBOX_LAST_ROOM = LOOPBOX_LINE_SAID + 3 };

static const char loopbox_script[] = ".github/factory/check.sh";
static const char *const loopbox_name[] = {[LOOPBOX_PATCH] = "loop-check-", [LOOPBOX_BASE] = "loop-base-"};
static const char loopbox_patch_steps[] =
    "set -e; mkdir -p \"$HOME\" /cache/tmp /cache/jui-tools /cache/xdg-cache; export TMPDIR=/cache/tmp XDG_CACHE_HOME=/cache/xdg-cache "
    "JUI_TOOLS_CACHE=/cache/jui-tools; exec timeout -k 30 \"$1\" bash .github/factory/check.sh \"$2\"";
static const char loopbox_base_steps[] =
    "set -e; mkdir -p \"$HOME\" /cache/tmp /cache/jui-tools /cache/xdg-cache; export TMPDIR=/cache/tmp XDG_CACHE_HOME=/cache/xdg-cache "
    "JUI_TOOLS_CACHE=/cache/jui-tools; "
    "tar -C /run/clone --exclude=./buck-out --exclude=./gate/toolchains/prefetched -cf - . | tar -C /work/repo -xf -; "
    "git diff -z --no-renames --name-only --diff-filter=M \"$2\" > /cache/tmp/changed; git reset -q --hard \"$2\"; git clean -qfd; "
    "printf 'README.md\\0' >> /cache/tmp/changed; while IFS= read -r -d '' file; do if [ -f \"$file\" ] && [ -x \"$file\" ]; then echo >> \"$file\"; "
    "elif [ -f \"$file\" ]; then chmod a+x \"$file\"; fi; done < /cache/tmp/changed; "
    "exec timeout -k 30 \"$1\" bash .github/factory/check.sh \"$2\"";
static const char loopbox_limits[] =
    "--network=none --user=1000:1000 --env=HOME=/tmp/home --read-only --cap-drop=ALL --security-opt=no-new-privileges --cpus=6 --memory=10g "
    "--memory-swap=10g --pids-limit=2048 --init --ulimit=core=0 --log-opt=max-size=4m --tmpfs=/tmp:rw,nosuid,nodev,size=1g,mode=1777 "
    "--tmpfs=/run/factory/tmp:rw,exec,nosuid,nodev,size=2g,mode=1777 --workdir=/work/repo --entrypoint=bash";

void loopbox_open(loopbox *box, const loopworld *world, const loopconf *conf) {
    box->world = world;
    box->conf = conf;
    box->said[0] = '\0';
    box->trouble[0] = '\0';
}

bool loopbox_is_on(const loopconf *conf) {
    return conf->check_image.len > 0 && conf->check_tools.len > 0 && conf->docker.len > 0 && conf->runs.len > 0;
}

static bool loopbox_fail(loopbox *box, const char *step, core_str_t said) {
    core_buf_t into;
    (void)core_buf_init(&into, box->trouble, sizeof box->trouble);
    looptext_put(&into, step);
    if (said.len > 0) looptext_put(&into, ": ");
    core_buf_put_str(&into, looptext_cut(said, LOOPBOX_TROUBLE_SAID));
    return false;
}

static void loopbox_begin_words(loopbox *box, const char *words) {
    (void)core_buf_init(&box->words, box->words_text, sizeof box->words_text);
    looptext_put(&box->words, words);
}

static bool loopbox_run(loopbox *box, const char *step) {
    if (!loopcommand_run(box->world, &box->command, &box->answer)) return loopbox_fail(box, step, box->answer.err);
    return box->answer.code == 0 || loopbox_fail(box, step, box->answer.err);
}

static void loopbox_mirror_git(loopbox *box, const char *words) {
    loopcommand_begin(&box->command, core_str_from_cstr("git"), LOOPBOX_SECONDS);
    loopcommand_add_words(&box->command, "-c core.hooksPath=/dev/null");
    loopcommand_add_words(&box->command, words);
    loopcommand_set(&box->command, "PATH=", box->world->search_path);
    loopcommand_set(&box->command, "GIT_DIR=", box->conf->text[LOOPCONF_MIRROR]);
    loopcommand_set(&box->command, "GIT_CONFIG_NOSYSTEM=", core_str_from_cstr("1"));
    loopcommand_set(&box->command, "GIT_CONFIG_GLOBAL=", core_str_from_cstr("/dev/null"));
    loopcommand_set(&box->command, "LC_ALL=", core_str_from_cstr("C"));
}

bool loopbox_base_has_check(loopbox *box, bool *has) {
    loopbox_mirror_git(box, "ls-tree -z");
    loopcommand_add(&box->command, box->base);
    loopcommand_add_words(&box->command, "--");
    loopcommand_add(&box->command, core_str_from_cstr(loopbox_script));
    if (!loopbox_run(box, "git ls-tree")) return false;
    *has = box->answer.out.len > 0;
    return true;
}

static void loopbox_put_script(loopbox *box, core_buf_t *into) {
    core_buf_put_str(into, box->conf->text[LOOPCONF_WORK]);
    looptext_put(into, "/check-");
    core_buf_put_u64(into, (uint64_t)box->run);
    looptext_put(into, ".sh");
}

static bool loopbox_lay_script(loopbox *box) {
    core_str_t script;
    loopbox_begin_words(box, "");
    core_buf_put_str(&box->words, box->base);
    core_buf_put_char(&box->words, ':');
    looptext_put(&box->words, loopbox_script);
    loopbox_mirror_git(box, "cat-file blob");
    loopcommand_add(&box->command, core_buf_str(&box->words));
    if (!loopbox_run(box, "git cat-file")) return false;
    script = box->answer.out;
    if (box->answer.cut || script.len == 0) return loopbox_fail(box, "the checks of the base cannot be read", (core_str_t){NULL, 0});
    loopbox_begin_words(box, "");
    loopbox_put_script(box, &box->words);
    return box->world->ops->lay(box->world->context, core_buf_str(&box->words), script)
           || loopbox_fail(box, "cannot write", core_buf_str(&box->words));
}

static void loopbox_add_joined(loopbox *box, const char *before, core_str_t text, const char *after) {
    core_buf_t into;
    (void)core_buf_init(&into, box->line, sizeof box->line);
    looptext_put(&into, before);
    core_buf_put_str(&into, text);
    looptext_put(&into, after);
    loopcommand_add(&box->command, core_buf_str(&into));
}

static void loopbox_add_run_folder(loopbox *box, const char *between, const char *after) {
    loopbox_begin_words(box, "");
    core_buf_put_str(&box->words, box->conf->runs);
    looptext_put(&box->words, between);
    core_buf_put_u64(&box->words, (uint64_t)box->run);
    loopbox_add_joined(box, "--volume=", core_buf_str(&box->words), after);
}

static void loopbox_add_name(loopbox *box, const char *before, loopbox_which which, const char *after) {
    loopbox_begin_words(box, loopbox_name[which]);
    core_buf_put_u64(&box->words, (uint64_t)box->run);
    loopbox_add_joined(box, before, core_buf_str(&box->words), after);
}

static void loopbox_begin(loopbox *box, loopbox_which which) {
    loopcommand_begin(&box->command, box->conf->docker, LOOPBOX_SECONDS);
    loopcommand_add_words(&box->command, "run -d");
    loopbox_add_name(box, "--name=", which, "");
    loopcommand_add_words(&box->command, loopbox_limits);
    loopbox_add_joined(box, "--volume=", box->conf->check_tools, ":/work/repo/gate/toolchains/prefetched:ro");
}

static bool loopbox_begin_steps(loopbox *box, const char *steps) {
    loopcommand_add(&box->command, box->conf->check_image);
    loopcommand_add_words(&box->command, "-c");
    loopcommand_add(&box->command, core_str_from_cstr(steps));
    loopcommand_add_words(&box->command, "check");
    loopcommand_add_number(&box->command, "", box->conf->check_minutes * LOOPBOX_SECONDS);
    loopcommand_add(&box->command, box->base);
    return loopbox_run(box, "the checks cannot start");
}

static bool loopbox_start_patch(loopbox *box) {
    if (!loopbox_lay_script(box)) return false;
    loopbox_begin(box, LOOPBOX_PATCH);
    loopbox_add_run_folder(box, "/", ":/work/repo");
    loopbox_add_run_folder(box, "/../cache/", ":/cache");
    loopbox_begin_words(box, "");
    loopbox_put_script(box, &box->words);
    loopbox_add_joined(box, "--volume=", core_buf_str(&box->words), ":/work/repo/.github/factory/check.sh:ro");
    return loopbox_begin_steps(box, loopbox_patch_steps);
}

static core_str_t loopbox_base_folder(loopbox *box, const char *below) {
    loopbox_begin_words(box, "");
    core_buf_put_str(&box->words, box->conf->text[LOOPCONF_WORK]);
    looptext_put(&box->words, "/base-");
    core_buf_put_u64(&box->words, (uint64_t)box->run);
    looptext_put(&box->words, below);
    return core_buf_str(&box->words);
}

static bool loopbox_drop_base(loopbox *box) {
    loopcommand_begin(&box->command, core_str_from_cstr("rm"), LOOPBOX_SECONDS);
    loopcommand_add_words(&box->command, "-rf --");
    loopcommand_add(&box->command, loopbox_base_folder(box, ""));
    return loopbox_run(box, "the tree of the base cannot be thrown away");
}

static bool loopbox_make_base(loopbox *box) {
    static const char *const below[] = {"/repo/gate/toolchains/prefetched", "/cache"};
    for (size_t index = 0; index < sizeof below / sizeof below[0]; index++) {
        const core_str_t folder = loopbox_base_folder(box, below[index]);
        if (!box->world->ops->make(box->world->context, folder)) return loopbox_fail(box, "cannot make", folder);
    }
    return true;
}

static bool loopbox_start_base(loopbox *box) {
    if (!loopbox_drop_base(box) || !loopbox_make_base(box)) return false;
    loopbox_begin(box, LOOPBOX_BASE);
    loopbox_add_run_folder(box, "/", ":/run/clone:ro");
    loopbox_add_joined(box, "--volume=", loopbox_base_folder(box, "/repo"), ":/work/repo");
    loopbox_add_joined(box, "--volume=", loopbox_base_folder(box, "/cache"), ":/cache");
    return loopbox_begin_steps(box, loopbox_base_steps);
}

static loopbox_state loopbox_state_of(core_str_t said) {
    if (said.len == 0) return LOOPBOX_NONE;
    if (looptext_begins(said, "running:")) return LOOPBOX_WORKS;
    if (looptext_begins(said, "exited:Exited (0)")) return LOOPBOX_GREEN;
    return looptext_begins(said, "exited:Exited (1)") ? LOOPBOX_RED : LOOPBOX_BROKEN;
}

static bool loopbox_look_at(loopbox *box, loopbox_which which, loopbox_state *state) {
    loopcommand_begin(&box->command, box->conf->docker, LOOPBOX_SECONDS);
    loopcommand_add_words(&box->command, "ps -a --format={{.State}}:{{.Status}}");
    loopbox_add_name(box, "--filter=name=^", which, "$");
    if (!loopbox_run(box, "the box of the checks cannot be looked at")) return false;
    *state = loopbox_state_of(core_str_trim(box->answer.out));
    return true;
}

static bool loopbox_is_told(core_str_t line, loopbox_state state) {
    return state != LOOPBOX_RED || core_str_find(line, core_str_from_cstr(": exit 0 |")) == CORE_NPOS;
}

static bool loopbox_next_told(core_str_t *said, core_str_t *line, loopbox_state state) {
    while (looptext_line(said, line)) {
        if (line->len == 0 || !loopbox_is_told(*line, state)) continue;
        *line = looptext_cut_bytes(*line, LOOPBOX_LINE_SAID);
        return true;
    }
    return false;
}

static size_t loopbox_told_bytes(core_str_t said, loopbox_state state) {
    size_t bytes = 1;
    core_str_t line;
    while (loopbox_next_told(&said, &line, state)) bytes += line.len + 1u;
    return bytes;
}

static void loopbox_keep_said(loopbox *box, core_str_t said, loopbox_state state) {
    size_t left = loopbox_told_bytes(said, state);
    core_buf_t into;
    core_str_t line;
    (void)core_buf_init(&into, box->said, sizeof box->said);
    while (loopbox_next_told(&said, &line, state)) {
        const bool names = looptext_begins(line, "CHECKS RED:");
        const size_t needs = names && left > line.len + LOOPBOX_LAST_ROOM ? line.len + LOOPBOX_LAST_ROOM : left;
        left -= line.len + 1u;
        if (core_buf_len(&into) + needs > sizeof box->said) continue;
        core_buf_put_str(&into, line);
        core_buf_put_char(&into, '\n');
    }
}

core_str_t loopbox_last_line(core_str_t said) {
    core_str_t line;
    core_str_t last = {NULL, 0};
    said = core_str_trim(said);
    while (looptext_line(&said, &line)) last = line;
    return last;
}

static bool loopbox_hear(loopbox *box, loopbox_which which, loopbox_state *state) {
    core_str_t last;
    loopcommand_begin(&box->command, box->conf->docker, LOOPBOX_SECONDS);
    loopcommand_add_words(&box->command, "logs --tail=400");
    loopbox_add_name(box, "", which, "");
    if (!loopbox_run(box, "the words of the checks cannot be read")) return false;
    last = loopbox_last_line(box->answer.out);
    if (*state == LOOPBOX_GREEN && !looptext_begins(last, "CHECKS GREEN: ")) *state = LOOPBOX_BROKEN;
    if (*state == LOOPBOX_RED && !looptext_begins(last, "CHECKS RED: ")) *state = LOOPBOX_BROKEN;
    loopbox_keep_said(box, box->answer.out, *state);
    return true;
}

bool loopbox_look(loopbox *box, loopbox_which which, loopbox_state *state) {
    if (!loopbox_look_at(box, which, state)) return false;
    return *state == LOOPBOX_NONE || *state == LOOPBOX_WORKS || loopbox_hear(box, which, state);
}

static bool loopbox_drop_one(loopbox *box, loopbox_which which) {
    loopcommand_begin(&box->command, box->conf->docker, LOOPBOX_SECONDS);
    loopcommand_add_words(&box->command, "rm --force");
    loopbox_add_name(box, "", which, "");
    return loopbox_run(box, "the box of the checks cannot be thrown away");
}

bool loopbox_start(loopbox *box, loopbox_which which) {
    return which == LOOPBOX_BASE ? loopbox_start_base(box) : loopbox_start_patch(box);
}

bool loopbox_drop(loopbox *box) {
    return loopbox_drop_one(box, LOOPBOX_PATCH) && loopbox_drop_one(box, LOOPBOX_BASE) && loopbox_drop_base(box);
}
