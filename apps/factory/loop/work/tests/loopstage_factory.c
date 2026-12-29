#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/tests/loopstage.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/sha256/sha256.h"

enum { LOOPSTAGE_ARENA = 65536, LOOPSTAGE_HASH = 8, LOOPSTAGE_ACTION = 3, LOOPSTAGE_PULLS = 1000, LOOPSTAGE_HEX = 16, LOOPSTAGE_TEN = 10 };

static const char *const loopstage_states[] = {
    [LOOPSTAGE_RUNNING] = "running", [LOOPSTAGE_READY] = "ready", [LOOPSTAGE_PUBLISHING] = "publishing",
    [LOOPSTAGE_PUBLISHED] = "published", [LOOPSTAGE_ENDED] = "agent failed", [LOOPSTAGE_GONE] = "discarded"};

static int64_t loopstage_wish(const loopcommand *command, const char *name) {
    static _Alignas(64) unsigned char memory[LOOPSTAGE_ARENA];
    const json_value_t *root = NULL;
    core_arena_t arena;
    int64_t number = 0;
    (void)core_arena_init(&arena, memory, sizeof memory);
    if (json_parse(&arena, core_str_from_cstr(command->word[LOOPSTAGE_ACTION + 1]), NULL, &root, NULL) != JSON_OK) return 0;
    (void)json_get_i64(json_obj_get(root, core_str_from_cstr(name)), &number);
    return number;
}

loopstage_run *loopstage_find(loopstage *stage, int64_t run) {
    for (uint32_t index = 0; index < stage->runs; index++) {
        if (stage->run[index].run == run) return &stage->run[index];
    }
    return NULL;
}

void loopstage_patch_of(int64_t run, core_buf_t *into) {
    looptext_put(into, "diff --git a/tools/old.py b/tools/x.py\npatch of run ");
    core_buf_put_u64(into, (uint64_t)run);
}

void loopstage_keep_patch(loopstage *stage, const char *patch, char digest[65]) {
    static const char digits[] = "0123456789abcdef";
    uint8_t bytes[SHA256_BYTES];
    const ports_kfs_t blobs = simfs_port(&stage->blobs.files);
    (void)sha256_of(patch, strlen(patch), bytes);
    for (size_t index = 0; index < SHA256_BYTES; index++) {
        digest[2u * index] = digits[bytes[index] / LOOPSTAGE_HEX];
        digest[2u * index + 1u] = digits[bytes[index] % LOOPSTAGE_HEX];
    }
    digest[2u * SHA256_BYTES] = '\0';
    (void)blobs.ops->replace(blobs.ctx, core_str_from_cstr(digest), patch, strlen(patch), 0600);
}

static void loopstage_say_list(loopstage *stage, core_buf_t *into) {
    for (uint32_t index = stage->runs; index > 0; index--) {
        loopstage_run *run = &stage->run[index - 1u];
        if (run->state == LOOPSTAGE_RUNNING && !stage->never_ends) run->state = stage->end_state != NULL ? LOOPSTAGE_ENDED : LOOPSTAGE_READY;
        looptext_put(into, "run ");
        core_buf_put_u64(into, (uint64_t)run->run);
        looptext_put(into, ": issue ");
        core_buf_put_u64(into, (uint64_t)run->issue);
        if (run->project > 0) looptext_put(into, " of project ");
        if (run->project > 0) core_buf_put_u64(into, (uint64_t)run->project);
        looptext_put(into, ", ");
        looptext_put(into, loopstage_states[run->state]);
        looptext_put(into, ", 5 s\n");
    }
}

static void loopstage_say_patch(loopstage *stage, const loopstage_run *run, core_buf_t *into) {
    char text[64];
    char digest[65];
    core_buf_t patch;
    (void)core_buf_init(&patch, text, sizeof text);
    loopstage_patch_of(run->run, &patch);
    loopstage_keep_patch(stage, text, digest);
    looptext_put(into, "\npatch: 1 file +1 -0, ");
    core_buf_put_u64(into, core_buf_len(&patch));
    looptext_put(into, " bytes, hash ");
    core_buf_put(into, digest, LOOPSTAGE_HASH);
}

static void loopstage_say_run(loopstage *stage, const loopstage_run *run, core_buf_t *into) {
    looptext_put(into, "state: ");
    looptext_put(into, run->state == LOOPSTAGE_ENDED ? stage->end_state : loopstage_states[run->state]);
    looptext_put(into, "\ntime: 5 s of at most 60 s\noutcome: success\ncause: none\nbase: base");
    loopstage_say_patch(stage, run, into);
    if (run->state == LOOPSTAGE_PUBLISHED) {
        looptext_put(into, "\npull request: #");
        core_buf_put_u64(into, (uint64_t)(LOOPSTAGE_PULLS + run->run));
        looptext_put(into, " open");
    }
    looptext_put(into, run->state == LOOPSTAGE_GONE ? "\npossible now: retry" : "\npossible now: discard, retry");
}

static const char loopstage_busy[] = "busy: run 6 is working on issue 5 of project 2 (o/other), and no more runs start at once";

static uint32_t loopstage_at_work(const loopstage *stage) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < stage->runs; index++) count += stage->run[index].state == LOOPSTAGE_RUNNING ? 1u : 0u;
    return count;
}

static int32_t loopstage_begin(loopstage *stage, int64_t issue, core_buf_t *into) {
    if (stage->refuses) looptext_put(into, "refused: no place");
    if (stage->refuses) return 1;
    if (loopstage_at_work(stage) >= stage->places) looptext_put(into, loopstage_busy);
    if (loopstage_at_work(stage) >= stage->places || stage->runs == LOOPSTAGE_RUNS) return 1;
    stage->run[stage->runs] = (loopstage_run){.run = LOOPSTAGE_FIRST_RUN + LOOPSTAGE_TEN * stage->runs, .issue = issue, .tree = true};
    looptext_put(into, "run ");
    core_buf_put_u64(into, (uint64_t)stage->run[stage->runs].run);
    looptext_put(into, " started for the issue");
    stage->runs++;
    stage->counts.starts++;
    return 0;
}

static int32_t loopstage_begin_wish(loopstage *stage, const loopcommand *command, core_buf_t *into) {
    const int32_t code = loopstage_begin(stage, loopstage_wish(command, "issue"), into);
    stage->counts.asks++;
    if (code == 0) stage->run[stage->runs - 1u].project = loopstage_wish(command, "project");
    return code;
}

static int32_t loopstage_publish(loopstage *stage, loopstage_run *run) {
    if (run->state != LOOPSTAGE_READY) return 1;
    if (stage->loses_publish) return 0;
    run->state = LOOPSTAGE_PUBLISHED;
    if (stage->clearing == run->run) stage->counts.clashes++;
    stage->counts.publishes++;
    return 0;
}

static int32_t loopstage_discard(loopstage *stage, loopstage_run *run) {
    if (stage->keeps_runs) return 1;
    if (!stage->discard_fails) run->state = LOOPSTAGE_GONE;
    stage->discarded = run->run;
    if (stage->clearing == run->run) stage->counts.clashes++;
    stage->counts.discards++;
    return 0;
}

static int32_t loopstage_again(loopstage *stage, const loopstage_run *run, core_buf_t *into) {
    stage->counts.agains++;
    if (stage->again_refused == NULL) return loopstage_begin(stage, run->issue, into);
    looptext_put(into, stage->again_refused);
    return 1;
}

static int32_t loopstage_stop(const loopstage *stage, loopstage_run *run) {
    if (stage->stop_refused) return 1;
    run->state = LOOPSTAGE_GONE;
    return 0;
}

static int32_t loopstage_unknown(core_buf_t *into) {
    looptext_put(into, "no such run");
    return 1;
}

static void loopstage_runs(loopstage *stage, core_buf_t *into) {
    loopstage_say_list(stage, into);
    if (stage->order_in_round != NULL) loopstage_put(stage, "orders", stage->order_in_round);
    stage->order_in_round = NULL;
}

static void loopstage_act(loopstage *stage, const loopcommand *command, loopworld_answer *answer) {
    const core_str_t action = core_str_from_cstr(command->word[LOOPSTAGE_ACTION]);
    loopstage_run *run = loopstage_find(stage, loopstage_wish(command, "run"));
    core_buf_t into;
    (void)core_buf_init(&into, stage->out, sizeof stage->out);
    if (looptext_is(action, "runs")) loopstage_runs(stage, &into);
    else if (looptext_is(action, "start")) answer->code = loopstage_begin_wish(stage, command, &into);
    else if (run == NULL) answer->code = loopstage_unknown(&into);
    else if (looptext_is(action, "run")) loopstage_say_run(stage, run, &into);
    else if (looptext_is(action, "again")) answer->code = loopstage_again(stage, run, &into);
    else if (looptext_is(action, "publish")) answer->code = loopstage_publish(stage, run);
    else if (looptext_is(action, "discard")) answer->code = loopstage_discard(stage, run);
    else answer->code = loopstage_stop(stage, run);
    answer->out = core_buf_str(&into);
}

bool loopstage_factory(loopstage *stage, const loopcommand *command, loopworld_answer *answer) {
    loopstage_act(stage, command, answer);
    if (stage->breaks_only != NULL && strcmp(command->word[LOOPSTAGE_ACTION], stage->breaks_only) != 0) return true;
    if (stage->factory_code != 0) answer->code = stage->factory_code;
    return true;
}
