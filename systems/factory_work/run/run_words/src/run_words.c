#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_words/run_words.h"

typedef struct words_reason {
    const char *words;
    uint8_t stage;
    uint8_t reason;
    uint8_t reserved[6];
} words_reason;

enum {
    WORDS_EXACT = 10000, WORDS_THOUSAND = 1000, WORDS_TENTH = 100000, WORDS_TENTHS = 10, WORDS_MILLIONS = 999500,
    WORDS_MINUTE = 60, WORDS_HOUR = 3600
};

static const char words_unknown[] = "an unknown reason";

static const words_reason words_own[] = {
    {.words = "the issue cannot be read, is too long, or has more comments than a run reads", .stage = RUN_STAGE_BRIEF, .reason = RUN_BRIEF_WHY_ISSUE},
    {.words = "the issue has no \"Done when\" list", .stage = RUN_STAGE_BRIEF, .reason = RUN_BRIEF_WHY_NO_DONE},
    {.words = "the rules cannot be read: AGENTS.md or .github/factory/brief.md is missing at the run's commit, "
              "brief.md is empty there, or both are too long together",
     .stage = RUN_STAGE_BRIEF, .reason = RUN_BRIEF_WHY_RULES},
    {.words = "the brief could not be stored", .stage = RUN_STAGE_BRIEF, .reason = RUN_BRIEF_WHY_STORE},
    {.words = "it was stopped", .stage = RUN_STAGE_BRIEF, .reason = RUN_BRIEF_WHY_STOPPED},
    {.words = "the issue was written by someone outside the repository, or written or changed by someone not among its people", .stage = RUN_STAGE_BRIEF,
     .reason = RUN_BRIEF_WHY_OUTSIDER},
    {.words = "the number belongs to a pull request, not to an issue", .stage = RUN_STAGE_BRIEF,
     .reason = RUN_BRIEF_WHY_PULL},
    {.words = "a key or a login token is in the note or in the issue; it is recorded here now, so replace it", .stage = RUN_STAGE_BRIEF,
     .reason = RUN_BRIEF_WHY_SECRET},
    {.words = "the brief could not be checked for keys and login tokens, try again", .stage = RUN_STAGE_BRIEF,
     .reason = RUN_BRIEF_WHY_UNCHECKED},
    {.words = "the clone is not at the commit of the brief", .stage = RUN_STAGE_CLONE, .reason = RUN_CLONE_WHY_MISMATCH},
    {.words = "it was stopped", .stage = RUN_STAGE_CLONE, .reason = RUN_CLONE_WHY_STOPPED},
    {.words = "the patch of the earlier run is no longer stored as it was, start the issue again",
     .stage = RUN_STAGE_CLONE, .reason = RUN_CLONE_WHY_STORE},
    {.words = "the patch of the earlier run breaks a rule of today, start the issue again",
     .stage = RUN_STAGE_CLONE, .reason = RUN_CLONE_WHY_CONTENT},
    {.words = "the earlier patch did not come out the same, start the issue again",
     .stage = RUN_STAGE_CLONE, .reason = RUN_CLONE_WHY_DIFFERENT},
    {.words = "the comparison with the earlier patch was cut short, try again",
     .stage = RUN_STAGE_CLONE, .reason = RUN_CLONE_WHY_PIECES},
    {.words = "a key or a login token is in the patch or in the report", .stage = RUN_STAGE_HARVEST, .reason = RUN_PATCH_WHY_SECRET},
    {.words = "the patch and the report could not be checked for keys and login tokens", .stage = RUN_STAGE_HARVEST,
     .reason = RUN_PATCH_WHY_UNCHECKED},
    {.words = "the agent's container could not be removed", .stage = RUN_STAGE_HARVEST, .reason = RUN_PATCH_WHY_CONTAINER},
    {.words = "this is not the patch or the report that was checked, or it is not good any more",
     .stage = RUN_STAGE_PUBLISH, .reason = RUN_WHY_CONTENT},
    {.words = "the change does not equal the patch that was shown", .stage = RUN_STAGE_PUBLISH,
     .reason = RUN_WHY_DIFFERENT},
    {.words = "the comparison with the patch was cut short, publish again", .stage = RUN_STAGE_PUBLISH,
     .reason = RUN_WHY_PIECES},
    {.words = "the branch on the server was moved or does not stand on the base of the run", .stage = RUN_STAGE_PUBLISH,
     .reason = RUN_WHY_BRANCH},
    {.words = "the patch or the text of the pull request contains a key or a login token", .stage = RUN_STAGE_PUBLISH,
     .reason = RUN_WHY_SECRET},
    {.words = "the patch or the text of the pull request could not be checked for keys and login tokens, publish again",
     .stage = RUN_STAGE_PUBLISH, .reason = RUN_WHY_UNCHECKED},
};

static const char *const words_common[] = {
    words_unknown,
    "the request was not valid",
    "it is being done already",
    "too many are being done at once",
    "a program could not start",
    "a program failed",
    "it was stopped, ran out of time or was lost in a restart",
    "a program answered something unexpected",
    "the content is not good",
    "a stored file is gone or could not be kept",
};

static const char *const words_verdicts[] = {
    "good",
    "the patch is empty",
    "the patch cannot be read",
    "the patch changes too many files",
    "the patch changes a file it must not change",
    "the patch has a symbolic link",
    "the patch has a submodule",
    "the patch has a binary file or unprintable bytes: such a file goes in by hand",
    "the patch has a strange file name",
    "the patch is too large",
    "the patch sets a strange file mode",
};

static const char *const words_outcomes[] = {"", "succeeded", "failed", "ran out of time", "stopped", "crashed"};

static const char *const words_causes[] = {
    "", "the time limit", "stopped on request", "killed", "lost in a restart", "the container could not start",
    "the model key was not accepted", "the model's limit is reached", "the model provider failed", "an error of the agent",
    "ended by a signal", "a bad exit code", "no output", "it went silent",
    "no answer from the service, the login is not to blame",
};

static const char *word_of(const char *const *words, size_t count, uint8_t index) {
    return index < count ? words[index] : words_unknown;
}

void run_words_put(core_buf_t *into, const char *word) {
    core_buf_put_str(into, core_str_from_cstr(word));
}

void run_words_count(core_buf_t *into, const char *before, uint64_t count, const char *after) {
    run_words_put(into, before);
    core_buf_put_u64(into, count);
    run_words_put(into, after);
}

static const uint64_t WORDS_HALF_DIVISOR = 2u;

static uint64_t nearest(uint64_t amount, uint64_t unit) {
    return amount / unit + (amount % unit >= unit / WORDS_HALF_DIVISOR ? 1u : 0u);
}

void run_words_amount(core_buf_t *into, uint64_t amount) {
    uint64_t tenths = nearest(amount, WORDS_TENTH);
    if (amount < WORDS_EXACT) {
        core_buf_put_u64(into, amount);
        return;
    }
    if (amount < WORDS_MILLIONS) {
        run_words_count(into, "", nearest(amount, WORDS_THOUSAND), " k");
        return;
    }
    run_words_count(into, "", tenths / WORDS_TENTHS, ".");
    run_words_count(into, "", tenths % WORDS_TENTHS, " M");
}

void run_words_span(core_buf_t *into, uint64_t seconds) {
    if (seconds < WORDS_MINUTE) {
        run_words_count(into, "", seconds, " s");
        return;
    }
    if (seconds >= WORDS_HOUR) run_words_count(into, "", seconds / WORDS_HOUR, " h ");
    run_words_count(into, "", seconds % WORDS_HOUR / WORDS_MINUTE, " min");
    if (seconds < WORDS_HOUR) run_words_count(into, " ", seconds % WORDS_MINUTE, " s");
}

void run_words_reason(core_buf_t *into, uint8_t stage, uint8_t reason) {
    for (size_t index = 0; index < sizeof words_own / sizeof words_own[0]; index++) {
        const words_reason *own = &words_own[index];
        if (own->stage != stage || own->reason != reason) continue;
        run_words_put(into, own->words);
        return;
    }
    run_words_put(into, word_of(words_common, sizeof words_common / sizeof words_common[0], reason));
}

void run_words_verdict(core_buf_t *into, uint8_t verdict) {
    size_t count = sizeof words_verdicts / sizeof words_verdicts[0];
    run_words_put(into, word_of(words_verdicts, count, verdict));
}

void run_words_agent(core_buf_t *into, uint8_t outcome, uint8_t cause) {
    if (outcome == 0u) return;
    run_words_put(into, ", the agent ");
    run_words_put(into, word_of(words_outcomes, sizeof words_outcomes / sizeof words_outcomes[0], outcome));
    if (cause == RUN_AGENT_CAUSE_NONE) return;
    run_words_put(into, " (");
    run_words_put(into, word_of(words_causes, sizeof words_causes / sizeof words_causes[0], cause));
    run_words_put(into, ")");
}
