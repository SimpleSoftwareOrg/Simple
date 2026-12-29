#include "apps/factory/loop/work/tests/loopstage.h"

#include <string.h>

#include "apps/factory/loop/read/looptext.h"

static const char loopstage_conf[] =
    "{\"factory_call\":\"factory-call\",\"factory_dir\":\"/\",\"blobs\":\"/blobs\",\"gh\":\"gh\",\"repo\":\"o/r\",\"label\":\"in progress\","
    "\"required\":\"ci green\",\"disk\":\"/\",\"runs\":\"/runs\",\"docker\":\"docker\","
    "\"work\":\"/work\",\"mirror\":\"/mirror\",\"guard\":\"guard\",\"guard_list\":\"/list\","
    "\"since\":5,\"minutes\":5,\"runs_at_once\":1,\"starts_a_day\":50,\"open_at_once\":4,\"tries\":3,\"reruns\":1,\"disk_floor_gb\":0,"
    "\"memory_floor_gb\":0,\"pause\":0,\"pull_pause\":0,\"authors\":[\"owner\"],\"never_labels\":[],\"judges\":[\"gate\"]}";

static ports_kfs_t loopstage_home(void *context) {
    loopstage *stage = context;
    return simfs_port(&stage->home.files);
}

void loopstage_put(loopstage *stage, const char *name, const char *text) {
    const ports_kfs_t home = simfs_port(&stage->home.files);
    (void)home.ops->replace(home.ctx, core_str_from_cstr(name), text, strlen(text), 0600);
}

bool loopstage_is_dead(loopstage *stage) {
    const ports_kfs_t home = loopstage_home(stage);
    uint64_t space = 0;
    return home.ops->free_bytes(home.ctx, &space) != PORTS_KFS_OK;
}

void loopstage_die_in_write(loopstage *stage, uint64_t write) {
    const simfs_fault_t fault = {.kind = SIMFS_FAULT_DIE, .arg = write};
    (void)simfs_fault(&stage->home.files, &fault);
}

bool loopstage_revive(loopstage *stage) {
    stage->clearing = 0;
    return simfs_revive(&stage->home.files);
}

bool loopstage_step(loopstage *stage) {
    if (loopstage_is_dead(stage)) return false;
    stage->steps++;
    return true;
}

static bool loopstage_lives(loopstage *stage) {
    if (stage->dies_at != 0 && stage->steps >= stage->dies_at) {
        stage->dies_at = 0;
        loopstage_die_in_write(stage, 1);
        loopstage_put(stage, "last", "word");
    }
    return !loopstage_is_dead(stage);
}

static int64_t loopstage_now_ms(void *context) {
    const loopstage *stage = context;
    return stage->now;
}

static bool loopstage_local(void *context, const char *form, core_buf_t *into) {
    const loopstage *stage = context;
    (void)form;
    looptext_put(into, stage->local);
    return true;
}

static bool loopstage_room(void *context, core_str_t disk, loopworld_room *room) {
    const loopstage *stage = context;
    (void)disk;
    *room = (loopworld_room){stage->disk_gb, stage->memory_is_short ? -1 : 1};
    return true;
}

static bool loopstage_read(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    (void)path;
    looptext_put(into, "gate judge");
    return true;
}

static bool loopstage_lay(void *context, core_str_t path, core_str_t bytes) {
    static const char alive[] = "/home/alive.json.new";
    static const char list[] = "/work/change.loop/old/tools/guard/files.tsv";
    loopstage *stage = context;
    const ports_kfs_t home = loopstage_home(context);
    if (looptext_is(path, list)) looptext_fit(stage->guard_list, sizeof stage->guard_list, bytes);
    if (!looptext_is(path, alive)) return !loopstage_is_dead(context);
    return home.ops->replace(home.ctx, core_str_from_cstr("alive.json.new"), bytes.ptr, bytes.len, 0600) == PORTS_KFS_OK;
}

static void loopstage_note(loopstage *stage, const char *verb, core_str_t object) {
    const size_t length = strlen(stage->did);
    core_buf_t into;
    if (sizeof stage->did - length <= object.len + LOOPSTAGE_LIST) return;
    (void)core_buf_init(&into, stage->did + length, sizeof stage->did - length);
    looptext_put(&into, verb);
    core_buf_put_char(&into, ' ');
    core_buf_put_str(&into, object);
    core_buf_put_char(&into, '\n');
}

bool loopstage_did(const loopstage *stage, const char *steps) {
    return strstr(stage->did, steps) != NULL;
}

static bool loopstage_make(void *context, core_str_t path) {
    loopstage_note(context, "make", path);
    return !loopstage_is_dead(context);
}

static bool loopstage_open(void *context, core_str_t path, ports_kfs_t *files) {
    loopstage *stage = context;
    core_str_t number = path;
    uint64_t run = 0;
    if (loopstage_is_dead(stage)) return false;
    if (looptext_is(path, "/blobs")) *files = simfs_port(stage->patch_is_lost ? &stage->readings[0].files : &stage->blobs.files);
    else if (looptext_take(&number, "/home/readings/") && looptext_take_number(&number, &run)) {
        *files = simfs_port(&stage->readings[(run - LOOPSTAGE_FIRST_RUN) / 10u % LOOPSTAGE_RUNS].files);
        if (stage->no_at_open == 1) loopstage_say(stage, (int64_t)run, stage->late_digest, "no");
        if (stage->no_at_open > 0) stage->no_at_open--;
    }
    return true;
}

static bool loopstage_move(void *context, const char *from, const char *into) {
    static char text[LOOPSTAGE_TEXT];
    loopstage *stage = context;
    const ports_kfs_t home = loopstage_home(context);
    size_t length = 0;
    if (!loopstage_step(stage)) return false;
    if (home.ops->read_all(home.ctx, core_str_from_cstr(from), text, sizeof text, &length) != PORTS_KFS_OK) return false;
    if (home.ops->replace(home.ctx, core_str_from_cstr(into), text, length, 0600) != PORTS_KFS_OK) return false;
    return home.ops->remove(home.ctx, core_str_from_cstr(from)) == PORTS_KFS_OK && loopstage_lives(stage);
}

static bool loopstage_real(void *context, core_str_t path, core_buf_t *into) {
    (void)context;
    core_buf_put_str(into, path);
    return true;
}

static loopworld_tree loopstage_look(void *context, const loopworld_output *output) {
    loopstage *stage = context;
    const loopstage_run *run = loopstage_find(stage, output->run);
    if (loopstage_is_dead(stage)) return LOOPWORLD_BROKEN;
    return run != NULL && run->tree ? LOOPWORLD_PLAIN : LOOPWORLD_NOTHING;
}

static loopworld_tree loopstage_clear(void *context, const loopworld_output *output, uint64_t *bytes) {
    loopstage *stage = context;
    loopstage_run *run = loopstage_find(stage, output->run);
    if (!loopstage_step(stage)) return LOOPWORLD_BROKEN;
    if (stage->clearing != 0 && stage->clearing != output->run) stage->counts.clashes++;
    if (stage->clearing != output->run) stage->clear_until = stage->steps + stage->clears_for;
    stage->clearing = 0;
    if (stage->cannot_clear == output->run) return LOOPWORLD_BROKEN;
    if (stage->steps < stage->clear_until) {
        stage->clearing = output->run;
        return loopstage_lives(stage) ? LOOPWORLD_GOES : LOOPWORLD_BROKEN;
    }
    run->tree = false;
    stage->counts.clears++;
    *bytes = LOOPSTAGE_ISSUE;
    return loopstage_lives(stage) ? LOOPWORLD_TAKEN : LOOPWORLD_BROKEN;
}

static void loopstage_leave(void *context) {
    loopstage *stage = context;
    stage->clearing = 0;
    stage->counts.left++;
}

static bool loopstage_is_base(const loopcommand *command) {
    for (uint32_t index = 0; index < command->words; index++) {
        if (looptext_has(core_str_from_cstr(command->word[index]), "loop-base-")) return true;
    }
    return false;
}

static void loopstage_keep_command(char *kept, const loopcommand *command) {
    core_buf_t into;
    (void)core_buf_init(&into, kept, LOOPSTAGE_TEXT);
    for (uint32_t index = 0; index < command->words; index++) {
        looptext_put(&into, command->word[index]);
        core_buf_put_char(&into, '\n');
    }
}

static void loopstage_start_check(loopstage *stage, const loopcommand *command, loopworld_answer *answer) {
    const bool base = loopstage_is_base(command);
    if (stage->check_refused) {
        answer->code = 125;
        return;
    }
    loopstage_note(stage, "run", core_str_from_cstr(base ? "base" : "patch"));
    stage->start_seconds = command->seconds;
    loopstage_keep_command(base ? stage->base_command : stage->check_command, command);
    *(base ? &stage->base_box : &stage->check_box) = loopstage_new_box(stage, answer);
    *(base ? &stage->counts.bases : &stage->counts.checks) += 1u;
}

static const char *loopstage_box_of(const loopstage *stage, const loopcommand *command) {
    const bool base = loopstage_is_base(command);
    const core_str_t kept = core_str_from_cstr(base ? stage->base_command : stage->check_command);
    for (uint32_t index = 0; index < command->words; index++) {
        core_str_t word = core_str_from_cstr(command->word[index]);
        if (looptext_take(&word, "--filter=label=") && core_str_find(kept, word) == CORE_NPOS) return "";
    }
    return base ? stage->base_box : stage->check_box;
}

static void loopstage_list_box(core_buf_t *into, const char *box, const char *command) {
    const char *run = strstr(command, "--label=run=");
    if (box == NULL || box[0] == '\0' || run == NULL) return;
    looptext_put(into, looptext_begins(core_str_from_cstr(box), "running:") ? "running " : "exited ");
    run += strlen("--label=run=");
    core_buf_put_str(into, (core_str_t){run, strcspn(run, "\n")});
    core_buf_put_char(into, '\n');
}

static core_str_t loopstage_list_boxes(loopstage *stage) {
    core_buf_t into;
    (void)core_buf_init(&into, stage->boxes, sizeof stage->boxes);
    loopstage_list_box(&into, stage->check_box, stage->check_command);
    loopstage_list_box(&into, stage->base_box, stage->base_command);
    looptext_put(&into, stage->strange_box == NULL ? "" : stage->strange_box);
    return core_buf_str(&into);
}

static bool loopstage_is_kept(const loopstage *stage, const loopcommand *command) {
    const core_str_t kept = core_str_from_cstr(loopstage_is_base(command) ? stage->base_command : stage->check_command);
    return core_str_find(kept, core_str_from_cstr(command->word[command->words - 1u])) != CORE_NPOS;
}

static void loopstage_drop_box(loopstage *stage, const loopcommand *command, loopworld_answer *answer) {
    const char *box = loopstage_is_base(command) ? stage->base_box : stage->check_box;
    const bool works = looptext_begins(core_str_from_cstr(box), "running:");
    answer->code = stage->drop_refused || (works && strcmp(command->word[2], "--force") != 0) ? 1 : 0;
    stage->counts.drops += answer->code == 0 ? 1u : 0u;
    if (answer->code == 0) loopstage_note(stage, "gone", core_str_from_cstr(command->word[command->words - 1u]));
    if (answer->code == 0 && loopstage_is_kept(stage, command)) *(loopstage_is_base(command) ? &stage->base_box : &stage->check_box) = "";
}

static void loopstage_look_box(loopstage *stage, const loopcommand *command, loopworld_answer *answer) {
    const char *made = loopstage_is_base(command) ? stage->base_command : stage->check_command;
    if (!loopstage_is_base(command)) loopstage_keep_command(stage->look_command, command);
    answer->code = stage->look_code;
    if (answer->code == 0) answer->out = loopstage_say_box(stage, loopstage_box_of(stage, command), made);
}

static void loopstage_stop_box(loopstage *stage, const loopcommand *command, loopworld_answer *answer) {
    const char **box = loopstage_is_base(command) ? &stage->base_box : &stage->check_box;
    answer->code = (*box)[0] == '\0' || stage->drop_refused ? 1 : 0;
    answer->err = core_str_from_cstr((*box)[0] == '\0' ? "Error response from daemon: No such container: x\n" : "no");
    if (answer->code == 0 && looptext_begins(core_str_from_cstr(*box), "running:")) *box = "exited:Exited (137) 1 second ago";
    if (answer->code == 0) loopstage_note(stage, "ended", core_str_from_cstr(command->word[command->words - 1u]));
}

static void loopstage_list_all(loopstage *stage, const loopcommand *command, loopworld_answer *answer) {
    bool own = false;
    stage->lists++;
    for (uint32_t index = 0; index < command->words; index++) own = own || strcmp(command->word[index], "--filter=label=loop=/work") == 0;
    answer->code = stage->list_refused ? 1 : 0;
    if (answer->code == 0) answer->out = own ? loopstage_list_boxes(stage) : core_str_from_cstr("running 99\n");
}

static bool loopstage_keeps(const loopstage *stage, core_str_t path) {
    if (stage->tree_is_shut && looptext_has(path, "/check-")) return true;
    return stage->tree_stays && looptext_has(path, "-20");
}

static void loopstage_open_tree(loopstage *stage, core_str_t path) {
    stage->tree_is_shut = false;
    loopstage_note(stage, "open", path);
}

static void loopstage_drop_tree(loopstage *stage, core_str_t path, loopworld_answer *answer) {
    const bool keeps = loopstage_keeps(stage, path);
    answer->code = keeps ? 1 : 0;
    if (keeps) answer->err = core_str_from_cstr("Permission denied");
    loopstage_note(stage, keeps ? "kept" : "rm", path);
}

static void loopstage_tree(loopstage *stage, const loopcommand *command, loopworld_answer *answer) {
    const core_str_t path = core_str_from_cstr(command->word[command->words - 1u]);
    if (strcmp(command->word[0], "chmod") == 0) loopstage_open_tree(stage, path);
    if (strcmp(command->word[0], "rm") == 0) loopstage_drop_tree(stage, path, answer);
}

static core_str_t loopstage_logs(const char *said) {
    static char text[LOOPSTAGE_TEXT];
    const size_t length = strlen(said) < sizeof text ? strlen(said) : sizeof text;
    for (size_t place = 0; place < length; place++) {
        text[place] = said[place];
        if (said[place] == '\1') text[place] = '\0';
    }
    return (core_str_t){text, length};
}

static bool loopstage_check(loopstage *stage, const loopcommand *command, loopworld_answer *answer) {
    const core_str_t word = core_str_from_cstr(command->word[1]);
    const bool base = loopstage_is_base(command);
    if (looptext_is(word, "run")) loopstage_start_check(stage, command, answer);
    else if (looptext_is(word, "logs")) answer->out = loopstage_logs(base ? stage->base_said : stage->check_said);
    else if (looptext_is(word, "rm")) loopstage_drop_box(stage, command, answer);
    else if (looptext_is(word, "ps") && strcmp(command->word[2], "-a") == 0) loopstage_look_box(stage, command, answer);
    else if (looptext_is(word, "stop")) loopstage_stop_box(stage, command, answer);
    else if (looptext_is(word, "ps") && strcmp(command->word[2], "--all") == 0) loopstage_list_all(stage, command, answer);
    else return false;
    return true;
}

static void loopstage_docker(loopstage *stage, const loopcommand *command, loopworld_answer *answer) {
    static const char boxes[] = "[{\"Mounts\":[{\"Source\":\"d/runs\"},{\"Source\":\"/runs/20\"}]}]";
    stage->now += stage->docker_ms;
    if (loopstage_check(stage, command, answer)) return;
    answer->out = core_str_from_cstr(stage->mounted ? "box\n" : "");
    if (strcmp(command->word[1], "inspect") == 0) answer->out = core_str_from_cstr(boxes);
}

static bool loopstage_print(void *context, core_str_t text) {
    loopstage *stage = context;
    const size_t used = strlen(stage->said);
    looptext_fit(stage->said + used, sizeof stage->said - used, text);
    return true;
}

static bool loopstage_rest(void *context, int64_t milliseconds) {
    loopstage *stage = context;
    stage->now += milliseconds;
    return !loopstage_is_dead(stage);
}

static core_str_t loopstage_entry(const loopstage *stage, const char *tree, const char *path) {
    static char text[LOOPSTAGE_NOTE];
    core_buf_t into;
    if (stage->base_has_no_check && strcmp(path, ".github/factory/check.sh") == 0) return core_str_from_cstr("");
    if (stage->base_has_no_list && strcmp(tree, "base") == 0 && strcmp(path, "tools/guard/files.tsv") == 0) return core_str_from_cstr("");
    (void)core_buf_init(&into, text, sizeof text);
    looptext_put(&into, "100644 blob ");
    looptext_put(&into, tree);
    looptext_put(&into, "\t");
    looptext_put(&into, path);
    core_buf_put_char(&into, '\0');
    return core_buf_str(&into);
}

static void loopstage_git(const loopstage *stage, const loopcommand *command, loopworld_answer *answer) {
    const core_str_t word = core_str_from_cstr(command->word[3]);
    if (looptext_is(word, "write-tree")) answer->out = core_str_from_cstr("tree\n");
    if (looptext_is(word, "diff-tree")) answer->out = (core_str_t){"notes.txt", sizeof "notes.txt"};
    if (looptext_is(word, "ls-tree")) answer->out = loopstage_entry(stage, command->word[5], command->word[7]);
    if (looptext_is(word, "ls-tree") && strcmp(command->word[7], ".github/factory/check.sh") == 0) answer->code = stage->entry_code;
    if (looptext_is(word, "cat-file")) answer->out = core_str_from_cstr(command->word[5]);
}

static bool loopstage_run_command(void *context, const loopcommand *command, loopworld_answer *answer) {
    loopstage *stage = context;
    const core_str_t name = core_str_from_cstr(command->word[0]);
    if (!loopstage_step(stage)) return false;
    if (looptext_is(name, "factory-call")) (void)loopstage_factory(stage, command, answer);
    if (looptext_is(name, "gh") && !loopstage_github(stage, command, answer)) return false;
    if (looptext_is(name, "git")) loopstage_git(stage, command, answer);
    if (looptext_is(name, "docker")) loopstage_docker(stage, command, answer);
    loopstage_tree(stage, command, answer);
    if (looptext_is(name, "du")) answer->out = core_str_from_cstr("400\t/runs/20\n23\t/runs/../cache/20\n");
    if (looptext_is(name, "guard")) {
        answer->code = stage->guard_code;
        answer->out = core_str_from_cstr("answer\nnotes.txt\ta line\n");
    }
    return loopstage_lives(stage);
}

static const loopworld_ops loopstage_ops = {
    .run = loopstage_run_command, .now_ms = loopstage_now_ms, .local = loopstage_local, .room = loopstage_room,
    .read = loopstage_read,       .lay = loopstage_lay,       .make = loopstage_make,   .open = loopstage_open,
    .move = loopstage_move,       .say = loopstage_print,     .rest = loopstage_rest,   .real = loopstage_real,
    .look = loopstage_look,       .clear = loopstage_clear,   .leave = loopstage_leave,
};

static void loopstage_empty(loopstage_files *files) {
    (void)simfs_init(&files->files, files->storage, sizeof files->storage, LOOPSTAGE_FILES, LOOPSTAGE_FILE_BYTES);
}

static void loopstage_put_answer(const loopstage *stage, core_buf_t *into, const loopstage_verdict *said) {
    looptext_put(into, "{\"digest\": \"");
    looptext_put(into, said->digest);
    looptext_put(into, "\", \"verdict\": \"");
    looptext_put(into, said->word);
    looptext_put(into, "\", \"closes\": true, \"reader\": \"");
    looptext_put(into, said->reader);
    looptext_put(into, "\", \"note\": \"");
    looptext_put(into, stage->note);
    looptext_put(into, "\"}");
}

static void loopstage_lay_answer(loopstage *stage, int64_t run, const char *file, core_str_t text) {
    const ports_kfs_t files = simfs_port(&stage->readings[(run - LOOPSTAGE_FIRST_RUN) / 10 % LOOPSTAGE_RUNS].files);
    (void)files.ops->replace(files.ctx, core_str_from_cstr(file), text.ptr, text.len, 0600);
}

void loopstage_answer(loopstage *stage, const char *file, const loopstage_verdict *said) {
    loopstage_answer_for(stage, LOOPSTAGE_FIRST_RUN, file, said);
}

void loopstage_answer_for(loopstage *stage, int64_t run, const char *file, const loopstage_verdict *said) {
    static char text[LOOPSTAGE_NOTE];
    core_buf_t into;
    (void)core_buf_init(&into, text, sizeof text);
    loopstage_put_answer(stage, &into, said);
    loopstage_lay_answer(stage, run, file, core_buf_str(&into));
}

void loopstage_say(loopstage *stage, int64_t run, const char *digest, const char *word) {
    static char text[LOOPSTAGE_NOTE];
    const loopstage_verdict said = {.digest = digest, .word = word, .reader = "anna"};
    char name[PORTS_KFS_NAME_MAX + 1u];
    core_buf_t into;
    core_buf_t file;
    (void)core_buf_init(&into, text, sizeof text);
    loopstage_put_answer(stage, &into, &said);
    (void)core_buf_init(&file, name, sizeof name);
    looptext_put(&file, word);
    core_buf_put_char(&file, '.');
    core_buf_put_str(&file, looptext_cut_bytes(core_str_from_cstr(digest), LOOPSTAGE_NAMED));
    looptext_put(&file, ".anna.json");
    loopstage_lay_answer(stage, run, core_buf_cstr(&file), core_buf_str(&into));
}

static void loopstage_empty_boxes(loopstage *stage) {
    stage->check_box = "";
    stage->check_said = "";
    stage->base_box = "";
    stage->base_said = "";
}

void loopstage_init(loopstage *stage) {
    memset(stage, 0, sizeof *stage);
    loopstage_empty(&stage->home);
    loopstage_empty(&stage->blobs);
    for (size_t index = 0; index < LOOPSTAGE_RUNS; index++) loopstage_empty(&stage->readings[index]);
    stage->now = 1777636800000;
    stage->places = 1;
    stage->disk_gb = 100;
    stage->note = "do it";
    loopstage_empty_boxes(stage);
    stage->local = "2026-05-01T12:00";
    stage->deploy = "success";
    stage->issue_comments = "";
    stage->issue_body = "## Done when\\n- [ ] it works\\n";
    stage->world = (loopworld){.ops = &loopstage_ops, .context = stage, .process = 1};
    stage->world.home = loopstage_home(stage);
    stage->world.home_path = core_str_from_cstr("/home");
    loopstage_put(stage, "conf.json", loopstage_conf);
    loopstage_put(stage, "tickets.json", "[{\"issue\": 7, \"why\": \"test\"}]");
}

static void loopstage_put_settings(core_buf_t *into, bool own_pause) {
    const core_str_t all = core_str_from_cstr(loopstage_conf + 1);
    core_str_t head;
    core_str_t tail;
    if (!own_pause || !core_str_split_once(all, core_str_from_cstr("\"pull_pause\":0,"), &head, &tail)) {
        core_buf_put_str(into, all);
        return;
    }
    core_buf_put_str(into, head);
    core_buf_put_str(into, tail);
}

void loopstage_add_settings(loopstage *stage, const char *settings) {
    static char text[LOOPSTAGE_NOTE];
    core_buf_t into;
    (void)core_buf_init(&into, text, sizeof text);
    looptext_put(&into, "{");
    looptext_put(&into, settings);
    looptext_put(&into, ",");
    loopstage_put_settings(&into, strstr(settings, "pull_pause") != NULL);
    loopstage_put(stage, "conf.json", core_buf_cstr(&into));
}

void loopstage_take_two(loopstage *stage) {
    static const char places[] = "\"runs_at_once\":";
    static char text[LOOPSTAGE_NOTE];
    core_str_t head;
    core_str_t tail;
    core_buf_t into;
    (void)core_buf_init(&into, text, sizeof text);
    (void)core_str_split_once(core_str_from_cstr(loopstage_conf), core_str_from_cstr(places), &head, &tail);
    core_buf_put_str(&into, head);
    looptext_put(&into, places);
    looptext_put(&into, "2");
    core_buf_put_str(&into, looptext_rest(tail, 1));
    loopstage_put(stage, "conf.json", core_buf_cstr(&into));
    loopstage_put(stage, "tickets.json", "[{\"issue\": 7, \"why\": \"test\"}, {\"issue\": 8, \"why\": \"test\"}]");
    stage->places = 2;
}
