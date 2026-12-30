#include <stddef.h>
#include <string.h>

#include "apps/factory/loop/issue/loopgithub.h"
#include "apps/factory/loop/issue/src/loopgithub_get.h"
#include "apps/factory/loop/read/looptext.h"

const char loopgithub_pull_query[] =
    "query=query($o:String!,$r:String!,$n:Int!){repository(owner:$o,name:$r){pullRequest(number:$n){id state isDraft headRefOid mergeable "
    "isInMergeQueue commits(last:1){nodes{commit{tree{oid} parents(first:3){nodes{oid}} "
    "statusCheckRollup{contexts(first:100){nodes{... on CheckRun{databaseId name status conclusion "
    "checkSuite{workflowRun{databaseId}}}}}}}}}}}}";

const char loopgithub_queue_query[] =
    "query=mutation($p:ID!,$h:GitObjectID!){enqueuePullRequest(input:{pullRequestId:$p,expectedHeadOid:$h}){mergeQueueEntry{position}}}";

typedef struct loopgithub_needed {
    core_str_t name;
    uint32_t ends;
    uint32_t good;
} loopgithub_needed;

static const json_value_t *loopgithub_nodes(const json_value_t *root, const char *name) {
    return loopgithub_get(loopgithub_get(root, name), "nodes");
}

static bool loopgithub_parents(const json_value_t *commit, loopgithub_pull *pull) {
    const json_value_t *nodes = loopgithub_nodes(commit, "parents");
    if (json_type(nodes) != JSON_ARRAY || json_len(nodes) > LOOPGITHUB_PARENTS) return false;
    for (size_t index = 0; index < json_len(nodes); index++) {
        if (!loopgithub_text(json_at(nodes, index), "oid", &pull->parent[index])) return false;
        pull->parents++;
    }
    return true;
}

static bool loopgithub_before(core_str_t left, core_str_t right) {
    const size_t both = left.len < right.len ? left.len : right.len;
    const int order = both == 0 ? 0 : memcmp(left.ptr, right.ptr, both);
    return order < 0 || (order == 0 && left.len < right.len);
}

static void loopgithub_add_name(loopgithub_pull *pull, core_str_t name) {
    uint32_t place = pull->bads;
    while (place > 0 && loopgithub_before(name, pull->bad[place - 1u])) {
        pull->bad[place] = pull->bad[place - 1u];
        place--;
    }
    pull->bad[place] = name;
    pull->bads++;
}

static void loopgithub_add_run(loopgithub_pull *pull, int64_t run) {
    uint32_t place = pull->runs;
    for (uint32_t index = 0; index < pull->runs; index++) {
        if (pull->run[index] == run) return;
    }
    while (place > 0 && run < pull->run[place - 1u]) {
        pull->run[place] = pull->run[place - 1u];
        place--;
    }
    pull->run[place] = run;
    pull->runs++;
}

static void loopgithub_add_job(loopgithub_pull *pull, core_str_t required, core_str_t name, const json_value_t *check) {
    const bool first = pull->job == 0 || core_str_eq(pull->failed, required);
    int64_t job = 0;
    if (!json_get_i64(loopgithub_get(check, "databaseId"), &job) || job <= 0) return;
    if (pull->job != 0 && core_str_eq(name, required)) return;
    if (!first && !loopgithub_before(name, pull->failed)) return;
    pull->failed = name;
    pull->job = job;
}

static bool loopgithub_is_bad(core_str_t conclusion) {
    return looptext_is(conclusion, "FAILURE") || looptext_is(conclusion, "TIMED_OUT") || looptext_is(conclusion, "CANCELLED");
}

static bool loopgithub_check(const json_value_t *check, loopgithub_needed *needed, loopgithub_pull *pull) {
    core_str_t name;
    core_str_t status;
    core_str_t conclusion;
    int64_t run = 0;
    if (json_len(check) == 0) return true;
    if (!loopgithub_text(check, "name", &name) || !loopgithub_text(check, "status", &status)) return false;
    conclusion = json_str_or(loopgithub_get(check, "conclusion"), (core_str_t){NULL, 0});
    if (core_str_eq(name, needed->name) && looptext_is(status, "COMPLETED")) {
        needed->ends++;
        needed->good += looptext_is(conclusion, "SUCCESS") ? 1u : 0u;
    }
    if (!loopgithub_is_bad(conclusion)) return true;
    loopgithub_add_name(pull, name);
    if (looptext_is(conclusion, "FAILURE")) loopgithub_add_job(pull, needed->name, name, check);
    if (json_get_i64(loopgithub_get(loopgithub_get(loopgithub_get(check, "checkSuite"), "workflowRun"), "databaseId"), &run)) {
        loopgithub_add_run(pull, run);
    }
    return true;
}

static bool loopgithub_checks(const json_value_t *commit, core_str_t required, loopgithub_pull *pull) {
    const json_value_t *rollup = loopgithub_get(commit, "statusCheckRollup");
    const json_value_t *nodes = loopgithub_nodes(rollup, "contexts");
    loopgithub_needed needed = {.name = required};
    if (json_type(rollup) == JSON_NULL) return true;
    if (json_type(nodes) != JSON_ARRAY || json_len(nodes) > LOOPGITHUB_CHECKS) return false;
    for (size_t index = 0; index < json_len(nodes); index++) {
        if (!loopgithub_check(json_at(nodes, index), &needed, pull)) return false;
    }
    pull->green = needed.ends > 0 && needed.good == needed.ends;
    pull->red = needed.good < needed.ends;
    if (pull->bads > 1 && core_str_eq(pull->failed, required)) pull->job = 0;
    return true;
}

static bool loopgithub_fields(const json_value_t *one, loopgithub_pull *pull) {
    core_str_t mergeable;
    if (!loopgithub_text(one, "id", &pull->node) || !loopgithub_text(one, "state", &pull->state)) return false;
    if (!loopgithub_text(one, "headRefOid", &pull->head) || !loopgithub_text(one, "mergeable", &mergeable)) return false;
    pull->conflict = looptext_is(mergeable, "CONFLICTING");
    return json_get_bool(loopgithub_get(one, "isInMergeQueue"), &pull->queued);
}

bool loopgithub_read_pull(core_arena_t *arena, core_str_t text, core_str_t required, loopgithub_pull *pull) {
    const json_value_t *root = loopgithub_root(arena, text);
    const json_value_t *repository = loopgithub_get(loopgithub_get(root, "data"), "repository");
    const json_value_t *one = loopgithub_get(repository, "pullRequest");
    const json_value_t *commit = loopgithub_get(json_at(loopgithub_nodes(one, "commits"), 0), "commit");
    memset(pull, 0, sizeof *pull);
    if (!loopgithub_fields(one, pull) || !loopgithub_text(loopgithub_get(commit, "tree"), "oid", &pull->tree)) return false;
    return loopgithub_parents(commit, pull) && loopgithub_checks(commit, required, pull);
}
