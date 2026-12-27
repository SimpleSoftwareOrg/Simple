#include "apps/factory/loop/box/check_box.h"
#include "apps/factory/loop/box/src/loopbox_parts.h"
#include "apps/factory/loop/read/looptext.h"

enum { LOOPBOX_SECONDS = 60, LOOPBOX_TROUBLE_SAID = 200, LOOPBOX_LINE_SAID = 400, LOOPBOX_LAST_ROOM = LOOPBOX_LINE_SAID + 3 };

static const char loopbox_script[] = ".github/factory/check.sh";
static const char *const loopbox_name[] = {[LOOPBOX_PATCH] = "loop-check-", [LOOPBOX_BASE] = "loop-base-"};
static const char *const loopbox_folder[] = {[LOOPBOX_PATCH] = "/check-", [LOOPBOX_BASE] = "/base-"};
static const char *const loopbox_word[] = {[LOOPBOX_PATCH] = "patch", [LOOPBOX_BASE] = "base"};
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
    return conf->check_image.len > 0;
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

static bool loopbox_try(loopbox *box) {
    return loopcommand_run(box->world, &box->command, &box->answer) && box->answer.code == 0;
}

static bool loopbox_run(loopbox *box, const char *step) {
    return loopbox_try(box) || loopbox_fail(box, step, box->answer.err);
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

static void loopbox_add_joined(loopbox *box, const char *before, core_str_t text, const char *after) {
    core_buf_t into;
    (void)core_buf_init(&into, box->line, sizeof box->line);
    looptext_put(&into, before);
    core_buf_put_str(&into, text);
    looptext_put(&into, after);
    loopcommand_add(&box->command, core_buf_str(&into));
}

static void loopbox_add_name(loopbox *box, const char *before, loopbox_which which, const char *after) {
    loopbox_begin_words(box, loopbox_name[which]);
    core_buf_put_u64(&box->words, (uint64_t)box->run);
    loopbox_add_joined(box, before, core_buf_str(&box->words), after);
}

static core_str_t loopbox_own_folder(loopbox *box, loopbox_which which, const char *below) {
    loopbox_begin_words(box, "");
    core_buf_put_str(&box->words, box->conf->text[LOOPCONF_WORK]);
    looptext_put(&box->words, loopbox_folder[which]);
    core_buf_put_u64(&box->words, (uint64_t)box->run);
    looptext_put(&box->words, below);
    return core_buf_str(&box->words);
}

static void loopbox_ask_of_folder(loopbox *box, loopbox_which which, const char *program, const char *words) {
    loopcommand_begin(&box->command, core_str_from_cstr(program), LOOPBOX_SECONDS);
    loopcommand_add_words(&box->command, words);
    loopcommand_add(&box->command, loopbox_own_folder(box, which, ""));
}

static bool loopbox_drop_folder(loopbox *box, loopbox_which which) {
    loopbox_ask_of_folder(box, which, "rm", "-rf --");
    if (loopbox_try(box)) return true;
    loopbox_ask_of_folder(box, which, "chmod", "-R u+rwX --");
    (void)loopbox_try(box);
    loopbox_ask_of_folder(box, which, "rm", "-rf --");
    return loopbox_run(box, "the tree of the checks cannot be thrown away");
}

static bool loopbox_make_folder(loopbox *box, loopbox_which which) {
    static const char *const below[] = {"/repo/gate/toolchains/prefetched", "/cache"};
    for (size_t index = 0; index < sizeof below / sizeof below[0]; index++) {
        const core_str_t folder = loopbox_own_folder(box, which, below[index]);
        if (!box->world->ops->make(box->world->context, folder)) return loopbox_fail(box, "cannot make", folder);
    }
    return true;
}

static void loopbox_add_patch(loopbox *box) {
    loopbox_begin_words(box, "");
    core_buf_put_str(&box->words, box->conf->text[LOOPCONF_BLOBS]);
    core_buf_put_char(&box->words, '/');
    core_buf_put_str(&box->words, box->patch);
    loopbox_add_joined(box, "--volume=", core_buf_str(&box->words), ":/run/patch:ro");
}

static void loopbox_add_run(loopbox *box, const char *before) {
    loopbox_begin_words(box, "");
    core_buf_put_u64(&box->words, (uint64_t)box->run);
    loopbox_add_joined(box, before, core_buf_str(&box->words), "");
}

static void loopbox_add_labels(loopbox *box, loopbox_which which) {
    loopbox_add_joined(box, "--label=loop=", box->conf->text[LOOPCONF_WORK], "");
    loopbox_add_run(box, "--label=run=");
    loopbox_add_joined(box, "--label=base=", box->base, "");
    loopbox_add_joined(box, "--label=patch=", box->patch, "");
    loopbox_add_joined(box, "--label=which=", core_str_from_cstr(loopbox_word[which]), "");
}

static void loopbox_add_mounts(loopbox *box, loopbox_which which) {
    loopbox_add_joined(box, "--volume=", loopbox_own_folder(box, which, "/repo"), ":/work/repo");
    loopbox_add_joined(box, "--volume=", loopbox_own_folder(box, which, "/cache"), ":/cache");
    loopbox_add_joined(box, "--volume=", box->conf->check_tools, ":/work/repo/gate/toolchains/prefetched:ro");
    loopbox_add_joined(box, "--volume=", box->conf->text[LOOPCONF_MIRROR], ":/run/mirror:ro");
    loopbox_add_joined(box, "--volume=", box->conf->gate_mirror, ":/run/gate-mirror:ro");
    loopbox_add_patch(box);
}

static void loopbox_add_steps(loopbox *box, loopbox_which which) {
    loopcommand_add(&box->command, box->conf->check_image);
    loopcommand_add_words(&box->command, "-c");
    loopcommand_add(&box->command, (core_str_t){(const char *)factory_loop_check_box, factory_loop_check_box_len});
    loopcommand_add_words(&box->command, "check");
    loopcommand_add_number(&box->command, "", box->conf->check_minutes * LOOPBOX_SECONDS);
    loopcommand_add(&box->command, box->base);
    loopcommand_add_words(&box->command, loopbox_word[which]);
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
    loopbox_add_joined(box, "--filter=label=loop=", box->conf->text[LOOPCONF_WORK], "");
    loopbox_add_joined(box, "--filter=label=base=", box->base, "");
    loopbox_add_joined(box, "--filter=label=patch=", box->patch, "");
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

static void loopbox_put_line(core_buf_t *into, core_str_t line) {
    for (size_t place = 0; place < line.len; place++) {
        char letter = line.ptr[place];
        if (letter == '\0') letter = ' ';
        core_buf_put_char(into, letter);
    }
    core_buf_put_char(into, '\n');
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
        loopbox_put_line(&into, line);
    }
}

core_str_t loopbox_last_line(core_str_t said) {
    core_str_t line;
    core_str_t last = {NULL, 0};
    said = core_str_trim(said);
    while (looptext_line(&said, &line)) last = line;
    return last;
}

static bool loopbox_is_green(core_str_t last, loopbox_which which) {
    return looptext_begins(last, "CHECKS GREEN: ") && (which == LOOPBOX_PATCH || !looptext_is(last, "CHECKS GREEN: 0"));
}

static bool loopbox_hear(loopbox *box, loopbox_which which, loopbox_state *state) {
    core_str_t last;
    loopcommand_begin(&box->command, box->conf->docker, LOOPBOX_SECONDS);
    loopcommand_add_words(&box->command, "logs --tail=400");
    loopbox_add_name(box, "", which, "");
    if (!loopbox_run(box, "the words of the checks cannot be read")) return false;
    last = loopbox_last_line(box->answer.out);
    if (*state == LOOPBOX_GREEN && !loopbox_is_green(last, which)) *state = LOOPBOX_BROKEN;
    if (*state == LOOPBOX_RED && !looptext_begins(last, "CHECKS RED: ")) *state = LOOPBOX_BROKEN;
    loopbox_keep_said(box, box->answer.out, *state);
    return true;
}

bool loopbox_look(loopbox *box, loopbox_which which, loopbox_state *state) {
    if (!loopbox_look_at(box, which, state)) return false;
    return *state == LOOPBOX_NONE || *state == LOOPBOX_WORKS || loopbox_hear(box, which, state);
}

static bool loopbox_ask_of_box(loopbox *box, loopbox_which which, const char *words) {
    loopcommand_begin(&box->command, box->conf->docker, LOOPBOX_SECONDS);
    loopcommand_add_words(&box->command, words);
    loopbox_add_name(box, "", which, "");
    if (loopbox_try(box) || looptext_has(box->answer.err, "No such container")) return true;
    return loopbox_fail(box, "the box of the checks cannot be thrown away", box->answer.err);
}

static bool loopbox_drop_whole(loopbox *box, loopbox_which which) {
    return loopbox_ask_of_box(box, which, "stop -t 0") && loopbox_drop_folder(box, which) && loopbox_ask_of_box(box, which, "rm --force");
}

bool loopbox_start(loopbox *box, loopbox_which which) {
    if (!loopbox_drop_whole(box, which) || !loopbox_make_folder(box, which)) return false;
    loopcommand_begin(&box->command, box->conf->docker, LOOPBOX_SECONDS);
    loopcommand_add_words(&box->command, "run -d");
    loopbox_add_name(box, "--name=", which, "");
    loopbox_add_labels(box, which);
    loopcommand_add_words(&box->command, loopbox_limits);
    loopbox_add_mounts(box, which);
    loopbox_add_steps(box, which);
    return loopbox_run(box, "the checks cannot start");
}

bool loopbox_list(loopbox *box, core_str_t *runs) {
    loopcommand_begin(&box->command, box->conf->docker, LOOPBOX_SECONDS);
    loopcommand_add_words(&box->command, "ps --all");
    loopcommand_add(&box->command, core_str_from_cstr("--format={{.State}} {{.Label \"run\"}}"));
    loopbox_add_joined(box, "--filter=label=loop=", box->conf->text[LOOPCONF_WORK], "");
    if (!loopbox_run(box, "the boxes of the checks cannot be listed")) return false;
    *runs = box->answer.out;
    return true;
}

bool loopbox_drop(loopbox *box) {
    const bool patch = loopbox_drop_whole(box, LOOPBOX_PATCH);
    return loopbox_drop_whole(box, LOOPBOX_BASE) && patch;
}
