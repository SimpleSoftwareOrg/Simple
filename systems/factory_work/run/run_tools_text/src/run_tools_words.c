#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_tools_text/run_tools_text.h"

typedef struct word_list {
    const char *const *words;
    size_t count;
} word_list;

static const char *const phase_words[] = {"free",       "preparing", "running", "harvesting", "ready",
                                          "publishing", "published", "failed",  "discarding", "discarded"};

static const char *const unfinished_words[RUN_ENDING_KINDS] = {
    "",
    "not finished: the agent was cut off",
    "not finished: the agent was stopped",
    "not finished: the agent crashed",
    "not finished: the agent ran out of time",
    "not finished: the model's limit is reached",
    "not finished: the agent failed",
    "",
    "",
    "not finished: the agent did not start",
};

static const char *const ending_words[RUN_ENDING_KINDS] = {
    "", "crashed: the factory was restarted", "stopped", "crashed", "timed out", "the model's limit is reached", "agent failed",
    "ended without changes", "ended with a refused patch", "the agent did not start"};

static const char *const outcome_words[] = {"none", "success", "agent failed", "timed out", "the model's limit is reached", "crashed"};

static const char *const cause_words[] = {
    "none",           "wall time limit",     "stopped by order", "killed",
    "lost",           "refused",             "sign-in failed",   "limit reached",
    "provider error", "error in the agent",  "ended by a signal", "exit code",
    "no output",      "no result reported",
    "no answer from the service, the login is not to blame"};

static const char *const verdict_words[] = {
    "good", "empty",  "malformed", "too many files", "a denied path", "a link", "a submodule",
    "a binary file or unprintable bytes", "an odd path", "too large", "a bad file mode"};

static const char *const pull_words[] = {"unknown", "open", "merged", "closed"};

static const char *const stage_words[] = {"none", "brief", "clone", "run", "harvest", "publish", "discard"};

static const char *const reason_words[] = {
    "unknown reason",   "bad input",         "already taken",  "no free place", "refused", "a step failed",
    "a step was ended", "unexpected output", "bad content",    "lost from the store"};

static const char *const brief_words[] = {
    "unknown reason", "bad input", "already taken", "no free place", "refused", "a step failed", "a step was ended",
    "unexpected output", "the issue cannot be used: it cannot be read, is too long, or has more comments than a run reads",
    "the issue has no Done-when list", "the rules cannot be read", "the brief cannot be stored", "stopped by order",
    "the issue was written by someone outside the repository, or written or changed by someone not among its people",
    "the number belongs to a pull request, not to an issue",
    "a key or a login token is in the note or in the issue; it is recorded here now, so replace it",
    "the brief could not be checked for keys and login tokens, try again"};

static const char *const clone_words[] = {
    "unknown reason", "bad input", "already taken", "no free place", "refused", "a step failed", "a step was ended",
    "unexpected output", "the base commit does not match", "stopped by order",
    "the patch of the earlier run is no longer stored as it was, start the issue again",
    "the patch of the earlier run breaks a rule of today, start the issue again",
    "the earlier patch did not come out the same, start the issue again",
    "the comparison with the earlier patch was cut short, try again"};

static const char *const publish_words[] = {
    "unknown reason", "bad input", "already taken", "no free place", "refused", "a step failed", "a step was ended",
    "unexpected output", "bad content", "lost from the store", "the change does not equal the patch that was shown",
    "the comparison with the patch was cut short, publish again",
    "the branch on the server was moved or does not stand on the base of the run",
    "the patch or the text of the pull request contains a key or a login token",
    "the patch or the text of the pull request could not be checked for keys and login tokens, publish again"};

static const char *const harvest_words[] = {
    "unknown reason", "bad input", "already taken", "no free place", "refused", "a step failed", "a step was ended",
    "unexpected output", "bad content", "lost from the store", "a key or a login token is in the patch or in the report",
    "the patch and the report could not be checked for keys and login tokens",
    "the agent's container could not be removed"};

static const char *word_of(word_list list, uint8_t which) {
    if (which >= list.count) return "unknown";
    return list.words[which];
}

const char *run_tools_phase_word(uint8_t phase) {
    return word_of((word_list){phase_words, sizeof phase_words / sizeof phase_words[0]}, phase);
}

static const char *freed_word(uint8_t phase) {
    return phase == RUN_PHASE_DISCARDED ? "discarded after the merge" : "discarding after the merge";
}

const char *run_tools_state_word(const run_ledger_row *row) {
    uint8_t ending = run_ledger_ending(row);
    if (run_ledger_freed(row)) return freed_word(row->phase);
    if (ending == RUN_ENDING_NONE) return run_tools_phase_word(row->phase);
    return word_of((word_list){ending_words, sizeof ending_words / sizeof ending_words[0]}, ending);
}

const char *run_tools_unfinished_word(const run_ledger_row *row) {
    uint8_t ending = run_ledger_unfinished(row);
    return word_of((word_list){unfinished_words, sizeof unfinished_words / sizeof unfinished_words[0]}, ending);
}

const char *run_tools_outcome_word(const run_ledger_row *row) {
    uint8_t outcome = row->outcome;
    if (outcome == RUN_AGENT_FAILED && row->cause == RUN_AGENT_CAUSE_STOPPED) return "stopped before the end";
    return word_of((word_list){outcome_words, sizeof outcome_words / sizeof outcome_words[0]}, outcome);
}

const char *run_tools_cause_word(uint8_t cause) {
    return word_of((word_list){cause_words, sizeof cause_words / sizeof cause_words[0]}, cause);
}

const char *run_tools_verdict_word(uint8_t verdict) {
    return word_of((word_list){verdict_words, sizeof verdict_words / sizeof verdict_words[0]}, verdict);
}

const char *run_tools_pull_word(uint8_t state) {
    return word_of((word_list){pull_words, sizeof pull_words / sizeof pull_words[0]}, state);
}

const char *run_tools_stage_word(uint8_t stage) {
    return word_of((word_list){stage_words, sizeof stage_words / sizeof stage_words[0]}, stage);
}

const char *run_tools_reason_word(uint8_t stage, uint8_t reason) {
    word_list list = {reason_words, sizeof reason_words / sizeof reason_words[0]};
    if (stage == RUN_STAGE_BRIEF) list = (word_list){brief_words, sizeof brief_words / sizeof brief_words[0]};
    if (stage == RUN_STAGE_CLONE) list = (word_list){clone_words, sizeof clone_words / sizeof clone_words[0]};
    if (stage == RUN_STAGE_HARVEST) list = (word_list){harvest_words, sizeof harvest_words / sizeof harvest_words[0]};
    if (stage == RUN_STAGE_PUBLISH) list = (word_list){publish_words, sizeof publish_words / sizeof publish_words[0]};
    return word_of(list, reason);
}
