#include "apps/factory/loop/box/check_box.h"
#include "apps/factory/loop/box/src/loopbox_parts.h"
#include "apps/factory/loop/read/looptext.h"

enum { LOOPBOX_SECONDS = 60, LOOPBOX_RUN_SECONDS = 300, LOOPBOX_STEP_SECONDS = 450, LOOPBOX_SECOND_MS = 1000, LOOPBOX_TROUBLE_SAID = 200 };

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
    box->from_ms = world->ops->now_ms(world->context);
    box->starts = 0;
    box->said[0] = '\0';
    box->trouble[0] = '\0';
}

bool loopbox_is_on(const loopconf *conf) {
    return conf->check_image.len > 0;
}

static bool loopbox_fail(loopbox *box, const char *step, core_str_t said) {
    core_buf_t into;
    CORE_BUF_START(&into, box->trouble);
    looptext_put(&into, step);
    if (said.len > 0) looptext_put(&into, ": ");
    core_buf_put_str(&into, looptext_cut(said, LOOPBOX_TROUBLE_SAID));
    return false;
}

static void loopbox_begin_words(loopbox *box, const char *words) {
    CORE_BUF_START(&box->words, box->words_text);
    looptext_put(&box->words, words);
}

static void loopbox_attempt(loopbox *box, bool *succeeded) {
    bool ran = loopcommand_run(box->world, &box->command, &box->answer) && box->answer.code == 0;
    if (succeeded != NULL) *succeeded = ran;
}

static bool loopbox_try(loopbox *box) {
    bool succeeded = false;
    loopbox_attempt(box, &succeeded);
    return succeeded;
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
    CORE_BUF_START(&into, box->line);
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
    loopbox_attempt(box, NULL);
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
    loopcommand_add_number(&box->command, "--label=start=", (int64_t)box->starts + 1);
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
    if (looptext_begins(said, "created:")) return LOOPBOX_CREATED;
    if (looptext_begins(said, "running:")) return LOOPBOX_WORKS;
    if (looptext_begins(said, "exited:Exited (0)")) return LOOPBOX_GREEN;
    return looptext_begins(said, "exited:Exited (1)") ? LOOPBOX_RED : LOOPBOX_BROKEN;
}

static uint64_t loopbox_starts_of(core_str_t said) {
    uint64_t starts = 0;
    return looptext_number_before(said, said.len, &starts) && starts > 0 ? starts : 1;
}

static bool loopbox_look_at(loopbox *box, loopbox_which which, loopbox_state *state) {
    loopcommand_begin(&box->command, box->conf->docker, LOOPBOX_SECONDS);
    loopcommand_add_words(&box->command, "ps -a");
    loopcommand_add(&box->command, core_str_from_cstr("--format={{.State}}:{{.Status}} {{.Label \"start\"}}"));
    loopbox_add_joined(box, "--filter=label=loop=", box->conf->text[LOOPCONF_WORK], "");
    loopbox_add_joined(box, "--filter=label=base=", box->base, "");
    loopbox_add_joined(box, "--filter=label=patch=", box->patch, "");
    loopbox_add_name(box, "--filter=name=^", which, "$");
    if (!loopbox_run(box, "the box of the checks cannot be looked at")) return false;
    *state = loopbox_state_of(core_str_trim(box->answer.out));
    box->starts = *state == LOOPBOX_CREATED ? loopbox_starts_of(core_str_trim(box->answer.out)) : 0;
    return true;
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
    loopbox_keep_said(box, box->answer.out, *state == LOOPBOX_RED);
    return true;
}

bool loopbox_look(loopbox *box, loopbox_which which, loopbox_state *state) {
    if (!loopbox_look_at(box, which, state)) return false;
    return *state <= LOOPBOX_WORKS || loopbox_hear(box, which, state);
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

static uint32_t loopbox_run_seconds(const loopbox *box) {
    const int64_t used = (box->world->ops->now_ms(box->world->context) - box->from_ms) / LOOPBOX_SECOND_MS;
    const int64_t left = LOOPBOX_STEP_SECONDS - used;
    if (left >= LOOPBOX_RUN_SECONDS) return LOOPBOX_RUN_SECONDS;
    if (left <= LOOPBOX_SECONDS) return LOOPBOX_SECONDS;
    return left & UINT16_MAX;
}

bool loopbox_start(loopbox *box, loopbox_which which) {
    if (!loopbox_drop_whole(box, which) || !loopbox_make_folder(box, which)) return false;
    loopcommand_begin(&box->command, box->conf->docker, loopbox_run_seconds(box));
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

static void loopbox_drop_into(loopbox *box, bool *dropped) {
    const bool patch = loopbox_drop_whole(box, LOOPBOX_PATCH);
    const bool base = loopbox_drop_whole(box, LOOPBOX_BASE);
    if (dropped != NULL) *dropped = base && patch;
}

bool loopbox_drop(loopbox *box) {
    bool dropped = false;
    loopbox_drop_into(box, &dropped);
    return dropped;
}

void loopbox_drop_now(loopbox *box) {
    loopbox_drop_into(box, NULL);
}
