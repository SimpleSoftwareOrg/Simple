#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/tests/loopstage.h"

enum { LOOPSTAGE_PULL_BASE = 1000, LOOPSTAGE_NUMBER = 3, LOOPSTAGE_TENS = 10, LOOPSTAGE_CHECK_NAME = 64 };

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

static bool loopstage_is_closed(const loopstage *stage, const char *number) {
    return stage->issue_closed && (stage->closed_issue[0] == '\0' || strcmp(stage->closed_issue, number) == 0);
}

static void loopstage_say_issue(const loopstage *stage, const char *number, core_buf_t *into) {
    looptext_put(into, "{\"number\":");
    looptext_put(into, number);
    looptext_put(into, ",\"state\":\"");
    looptext_put(into, loopstage_is_closed(stage, number) ? "CLOSED" : "OPEN");
    looptext_put(into, "\",\"labels\":[");
    if (stage->marked && strcmp(number, "7") == 0) looptext_put(into, "{\"name\":\"in progress\"}");
    looptext_put(into, "],\"author\":{\"login\":\"owner\"},\"title\":\"A\",\"body\":\"");
    looptext_put(into, stage->first_body != NULL && strcmp(number, "7") == 0 ? stage->first_body : stage->issue_body);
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
        looptext_fit(stage->closed_issue, sizeof stage->closed_issue, core_str_from_cstr(command->word[LOOPSTAGE_NUMBER]));
        stage->counts.closes++;
    }
}

static const char *loopstage_pull_state(const loopstage_run *run) {
    if (run->merged) return "MERGED";
    return run->closed ? "CLOSED" : "OPEN";
}

static bool loopstage_is_red(const loopstage *stage, const loopstage_run *run) {
    return stage->red && (stage->reds == 0 || run < &stage->run[stage->reds]);
}

static void loopstage_say_check(const loopstage *stage, const char *name, bool red, core_buf_t *into) {
    if (stage->log != NULL) looptext_put(into, "\"databaseId\":77,");
    looptext_put(into, "\"checkSuite\":{\"workflowRun\":{\"databaseId\":88}},");
    looptext_put(into, "\"name\":\"");
    looptext_put(into, name);
    looptext_put(into, "\",\"status\":\"COMPLETED\",\"conclusion\":\"");
    looptext_put(into, red ? "FAILURE\"" : "SUCCESS\"");
}

static void loopstage_say_checks(const loopstage *stage, bool red, core_buf_t *into) {
    char text[LOOPSTAGE_CHECK_NAME];
    core_buf_t name;
    for (uint32_t other = 0; red && other < stage->others; other++) {
        (void)core_buf_init(&name, text, sizeof text);
        looptext_put(&name, "checks / folder-");
        core_buf_put_u64(&name, other / LOOPSTAGE_TENS);
        core_buf_put_u64(&name, other % LOOPSTAGE_TENS);
        looptext_put(&name, " on linux");
        loopstage_say_check(stage, core_buf_cstr(&name), true, into);
        looptext_put(into, "},{");
    }
    loopstage_say_check(stage, "ci green", red, into);
}

static void loopstage_say_pull(const loopstage *stage, loopstage_run *run, core_buf_t *into) {
    if (run->queued && !stage->queue_waits) run->merged = true;
    looptext_put(into, "{\"data\":{\"repository\":{\"pullRequest\":{\"id\":\"");
    core_buf_put_u64(into, (uint64_t)(LOOPSTAGE_PULL_BASE + run->run));
    looptext_put(into, "\",\"state\":\"");
    looptext_put(into, loopstage_pull_state(run));
    looptext_put(into, "\",\"headRefOid\":\"");
    looptext_put(into, run->moved ? "another" : "head");
    looptext_put(into, "\",\"mergeable\":\"");
    looptext_put(into, stage->conflicts ? "CONFLICTING" : "MERGEABLE");
    looptext_put(into, "\",\"isInMergeQueue\":");
    looptext_put(into, run->queued ? "true" : "false");
    looptext_put(into, ",\"commits\":{\"nodes\":[{\"commit\":{\"tree\":{\"oid\":\"tree\"},\"parents\":{\"nodes\":[{\"oid\":\"base\"}]},");
    looptext_put(into, "\"statusCheckRollup\":{\"contexts\":{\"nodes\":[{");
    loopstage_say_checks(stage, loopstage_is_red(stage, run), into);
    looptext_put(into, "}]}}}}]}}}}}");
}

static bool loopstage_graph(loopstage *stage, const loopcommand *command, core_buf_t *into) {
    const core_str_t query = loopstage_after(command, "query=");
    loopstage_run *run = loopstage_pull(stage, loopstage_after(command, looptext_has(query, "enqueue") ? "p=" : "n="));
    if (run == NULL) return false;
    if (!looptext_has(query, "enqueue")) {
        loopstage_say_pull(stage, run, into);
        return looptext_has(query, "CheckRun{databaseId name status conclusion ") && looptext_has(query, "checkSuite{workflowRun{databaseId}}");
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

static void loopstage_say_run(loopstage *stage, const loopcommand *command, core_buf_t *into) {
    if (loopstage_has_word(command, "rerun") && loopstage_has_word(command, "88")) stage->counts.reruns++;
    if (!loopstage_has_word(command, "--log-failed")) {
        loopstage_say_deploy(stage, command, into);
        return;
    }
    stage->counts.logs++;
    if (loopstage_has_word(command, "77")) looptext_put(into, stage->log);
}

static bool loopstage_close_pull(loopstage *stage, const loopcommand *command) {
    loopstage_run *run = loopstage_pull(stage, core_str_from_cstr(command->word[LOOPSTAGE_NUMBER]));
    if (run == NULL || stage->close_refused || !looptext_is(core_str_from_cstr(loopstage_pull_state(run)), "OPEN")) return false;
    run->closed = true;
    stage->counts.leaves++;
    return true;
}

static bool loopstage_base_question(const loopcommand *command) {
    static const char filter[] = ".check_runs | if length > 0 and all(.[]; .status == \"completed\" and .conclusion == \"success\") "
                                 "then \"green\" else \"not green\" end";
    return loopstage_has_word(command, "check_name=ci green") && loopstage_has_word(command, "repos/o/r/commits/base/check-runs")
           && loopstage_has_word(command, filter);
}

static bool loopstage_breaks(const loopstage *stage, const loopcommand *command) {
    if (stage->silent || (stage->refused != NULL && loopstage_has_word(command, stage->refused))) return true;
    if (stage->deploy_breaks && loopstage_has_word(command, "--workflow")) return true;
    return stage->lost_issue != NULL && loopstage_has_word(command, "issue") && loopstage_has_word(command, stage->lost_issue);
}

static void loopstage_say_left(const loopstage *stage, const loopcommand *command, core_buf_t *into) {
    static const char least[] = "[.resources.core.remaining, .resources.graphql.remaining] | min";
    if (loopstage_has_word(command, least)) looptext_put(into, stage->left != NULL ? stage->left : "4999\n");
}

static void loopstage_say_pulls(loopstage *stage, core_buf_t *into) {
    looptext_put(into, stage->pulls != NULL ? stage->pulls : "[]");
    stage->counts.pull_lists++;
}

static bool loopstage_reply(loopstage *stage, const loopcommand *command, core_buf_t *into) {
    if (loopstage_has_word(command, "graphql")) return loopstage_graph(stage, command, into);
    if (loopstage_has_word(command, "pr") && loopstage_has_word(command, "close")) return loopstage_close_pull(stage, command);
    if (loopstage_has_word(command, "comment")) stage->counts.tells++;
    if (loopstage_has_word(command, "issue")) loopstage_issue(stage, command, into);
    else if (loopstage_has_word(command, "run")) loopstage_say_run(stage, command, into);
    else if (loopstage_base_question(command)) looptext_put(into, stage->base_red ? "not green\n" : "green\n");
    else if (loopstage_has_word(command, "rate_limit")) loopstage_say_left(stage, command, into);
    else loopstage_say_pulls(stage, into);
    return true;
}

bool loopstage_github(loopstage *stage, const loopcommand *command, loopworld_answer *answer) {
    core_buf_t into;
    bool good;
    (void)core_buf_init(&into, stage->out, sizeof stage->out);
    stage->counts.questions++;
    if (loopstage_has_word(command, "issue") && loopstage_has_word(command, "view")) stage->counts.looks++;
    good = !loopstage_breaks(stage, command) && loopstage_reply(stage, command, &into);
    answer->code = good ? 0 : 1;
    answer->cut = stage->too_long && loopstage_has_word(command, "7");
    answer->out = core_buf_str(&into);
    return !answer->cut;
}
