#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/tests/loopstage.h"

enum { LOOPSTAGE_PULL_BASE = 1000, LOOPSTAGE_NUMBER = 3 };

static bool loopstage_has_word(const loopcommand *command, const char *word) {
    for (uint32_t index = 0; index < command->words; index++) {
        if (strcmp(command->word[index], word) == 0) return true;
    }
    return false;
}

static core_str_t loopstage_after(const loopcommand *command, const char *head) {
    for (uint32_t index = 0; index < command->words; index++) {
        const core_str_t word = core_str_from_cstr(command->word[index]);
        if (looptext_begins(word, head)) return looptext_rest(word, strlen(head));
    }
    return (core_str_t){NULL, 0};
}

static loopstage_run *loopstage_pull(loopstage *stage, core_str_t number) {
    uint64_t pull = 0;
    if (!looptext_take_number(&number, &pull)) return NULL;
    return loopstage_find(stage, (int64_t)pull - LOOPSTAGE_PULL_BASE);
}

static void loopstage_say_issue(const loopstage *stage, const char *number, core_buf_t *into) {
    looptext_put(into, "{\"number\":");
    looptext_put(into, number);
    looptext_put(into, ",\"state\":\"");
    looptext_put(into, stage->issue_closed ? "CLOSED" : "OPEN");
    looptext_put(into, "\",\"labels\":[");
    if (stage->marked && strcmp(number, "7") == 0) looptext_put(into, "{\"name\":\"in progress\"}");
    looptext_put(into, "],\"author\":{\"login\":\"owner\"},\"title\":\"A\",\"body\":\"");
    looptext_put(into, stage->issue_body);
    looptext_put(into, "\",\"comments\":[");
    looptext_put(into, stage->issue_comments);
    looptext_put(into, "]}");
}

static void loopstage_issue(loopstage *stage, const loopcommand *command, core_buf_t *into) {
    if (loopstage_has_word(command, "view")) loopstage_say_issue(stage, command->word[LOOPSTAGE_NUMBER], into);
    if (loopstage_has_word(command, "edit")) {
        stage->marked = loopstage_has_word(command, "--add-label");
        stage->counts.marks++;
    }
    if (loopstage_has_word(command, "close")) {
        stage->issue_closed = true;
        stage->counts.closes++;
    }
}

static const char *loopstage_pull_state(const loopstage_run *run) {
    if (run->merged) return "MERGED";
    return run->closed ? "CLOSED" : "OPEN";
}

static void loopstage_say_pull(const loopstage *stage, loopstage_run *run, core_buf_t *into) {
    if (run->queued) run->merged = true;
    looptext_put(into, "{\"data\":{\"repository\":{\"pullRequest\":{\"id\":\"");
    core_buf_put_u64(into, (uint64_t)(LOOPSTAGE_PULL_BASE + run->run));
    looptext_put(into, "\",\"state\":\"");
    looptext_put(into, loopstage_pull_state(run));
    looptext_put(into, "\",\"headRefOid\":\"head\",\"mergeable\":\"");
    looptext_put(into, stage->conflicts ? "CONFLICTING" : "MERGEABLE");
    looptext_put(into, "\",\"isInMergeQueue\":");
    looptext_put(into, run->queued ? "true" : "false");
    looptext_put(into, ",\"commits\":{\"nodes\":[{\"commit\":{\"tree\":{\"oid\":\"tree\"},\"parents\":{\"nodes\":[{\"oid\":\"base\"}]},");
    looptext_put(into, "\"statusCheckRollup\":{\"contexts\":{\"nodes\":[{\"checkSuite\":{\"workflowRun\":{\"databaseId\":88}},");
    looptext_put(into, "\"name\":\"ci green\",\"status\":\"COMPLETED\",\"conclusion\":\"");
    looptext_put(into, stage->red ? "FAILURE" : "SUCCESS");
    looptext_put(into, "\"}]}}}}]}}}}}");
}

static bool loopstage_graph(loopstage *stage, const loopcommand *command, core_buf_t *into) {
    const core_str_t query = loopstage_after(command, "query=");
    loopstage_run *run = loopstage_pull(stage, loopstage_after(command, looptext_has(query, "enqueue") ? "p=" : "n="));
    if (run == NULL) return false;
    if (!looptext_has(query, "enqueue")) {
        loopstage_say_pull(stage, run, into);
        return true;
    }
    if (!looptext_is(loopstage_after(command, "h="), "head")) return false;
    run->queued = true;
    stage->counts.queues++;
    looptext_put(into, "{}");
    return true;
}

static void loopstage_say_deploy(const loopstage *stage, const loopcommand *command, core_buf_t *into) {
    if (!loopstage_has_word(command, "main") || !loopstage_has_word(command, "push")) return;
    looptext_put(into, "[{\"conclusion\":\"");
    looptext_put(into, stage->deploy);
    looptext_put(into, "\"}]");
}

static bool loopstage_breaks(const loopstage *stage, const loopcommand *command) {
    if (stage->silent || (stage->refused != NULL && loopstage_has_word(command, stage->refused))) return true;
    if (stage->deploy_breaks && loopstage_has_word(command, "--workflow")) return true;
    return stage->lost_issue != NULL && loopstage_has_word(command, "issue") && loopstage_has_word(command, stage->lost_issue);
}

bool loopstage_github(loopstage *stage, const loopcommand *command, loopworld_answer *answer) {
    core_buf_t into;
    bool good = true;
    (void)core_buf_init(&into, stage->out, sizeof stage->out);
    if (loopstage_has_word(command, "issue") && loopstage_has_word(command, "view")) stage->counts.looks++;
    if (loopstage_has_word(command, "graphql")) good = loopstage_graph(stage, command, &into);
    else if (loopstage_has_word(command, "issue")) loopstage_issue(stage, command, &into);
    else if (loopstage_has_word(command, "run")) loopstage_say_deploy(stage, command, &into);
    else looptext_put(&into, "[]");
    answer->code = good && !loopstage_breaks(stage, command) ? 0 : 1;
    answer->cut = stage->too_long && loopstage_has_word(command, "7");
    answer->out = core_buf_str(&into);
    return !answer->cut;
}
