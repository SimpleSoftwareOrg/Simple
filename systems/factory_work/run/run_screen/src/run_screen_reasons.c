#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_screen/src/run_screen_words.h"

typedef struct run_screen_reason {
    const char *words;
    uint8_t stage;
    uint8_t reason;
    uint8_t reserved[6];
} run_screen_reason;

static const char run_screen_unknown[] = "an unknown reason";

static const run_screen_reason run_screen_own[] = {
    {.words = "the issue cannot be read or is too long", .stage = RUN_STAGE_BRIEF, .reason = RUN_BRIEF_WHY_ISSUE},
    {.words = "the issue has no \"Done when\" list", .stage = RUN_STAGE_BRIEF, .reason = RUN_BRIEF_WHY_NO_DONE},
    {.words = "the repository's AGENTS.md is too long", .stage = RUN_STAGE_BRIEF, .reason = RUN_BRIEF_WHY_RULES},
    {.words = "the brief could not be stored", .stage = RUN_STAGE_BRIEF, .reason = RUN_BRIEF_WHY_STORE},
    {.words = "the clone is not at the commit of the brief", .stage = RUN_STAGE_CLONE, .reason = RUN_CLONE_WHY_MISMATCH},
    {.words = "it was stopped", .stage = RUN_STAGE_CLONE, .reason = RUN_CLONE_WHY_STOPPED},
    {.words = "the model key is in the patch or in the report", .stage = RUN_STAGE_HARVEST, .reason = RUN_PATCH_WHY_SECRET},
    {.words = "the patch and the report could not be checked for the model key", .stage = RUN_STAGE_HARVEST,
     .reason = RUN_PATCH_WHY_UNCHECKED},
    {.words = "this is not the patch or the report that was checked, or it is not good any more",
     .stage = RUN_STAGE_PUBLISH, .reason = RUN_WHY_CONTENT},
    {.words = "the change does not equal the patch that was shown", .stage = RUN_STAGE_PUBLISH,
     .reason = RUN_WHY_DIFFERENT},
    {.words = "the comparison with the patch was cut short, publish again", .stage = RUN_STAGE_PUBLISH,
     .reason = RUN_WHY_PIECES},
    {.words = "the branch on the server was moved or does not stand on the base of the run", .stage = RUN_STAGE_PUBLISH,
     .reason = RUN_WHY_BRANCH},
    {.words = "the patch or the text of the pull request contains the model key", .stage = RUN_STAGE_PUBLISH,
     .reason = RUN_WHY_SECRET},
    {.words = "the patch or the text of the pull request could not be checked for the model key, publish again",
     .stage = RUN_STAGE_PUBLISH, .reason = RUN_WHY_UNCHECKED},
};

static const char *const run_screen_common[] = {
    run_screen_unknown,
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

static const char *const run_screen_verdicts[] = {
    "good",
    "the patch is empty",
    "the patch cannot be read",
    "the patch changes too many files",
    "the patch changes a file it must not change",
    "the patch has a symbolic link",
    "the patch has a submodule",
    "the patch has a binary file",
    "the patch has a strange file name",
    "the patch is too large",
    "the patch sets a strange file mode",
};

static const char *const run_screen_outcomes[] = {"", "succeeded", "failed", "ran out of time", "ran out of quota", "crashed"};

static const char *const run_screen_causes[] = {
    "", "the time limit", "stopped on request", "killed", "lost in a restart", "the container could not start",
    "the model key was not accepted", "the model's quota is used up", "the model provider failed", "an error of the agent",
    "ended by a signal", "a bad exit code", "no output", "it went silent",
};

static const char *word_of(const char *const *words, size_t count, uint8_t index) {
    return index < count ? words[index] : run_screen_unknown;
}

void run_screen_put_word(core_buf_t *into, const char *word) {
    core_buf_put_str(into, core_str_from_cstr(word));
}

void run_screen_put_reason(core_buf_t *into, uint8_t stage, uint8_t reason) {
    for (size_t index = 0; index < sizeof run_screen_own / sizeof run_screen_own[0]; index++) {
        const run_screen_reason *own = &run_screen_own[index];
        if (own->stage != stage || own->reason != reason) continue;
        run_screen_put_word(into, own->words);
        return;
    }
    run_screen_put_word(into, word_of(run_screen_common, sizeof run_screen_common / sizeof run_screen_common[0], reason));
}

void run_screen_put_verdict(core_buf_t *into, uint8_t verdict) {
    size_t count = sizeof run_screen_verdicts / sizeof run_screen_verdicts[0];
    run_screen_put_word(into, word_of(run_screen_verdicts, count, verdict));
}

void run_screen_put_agent(core_buf_t *into, const run_ledger_row *row) {
    if (row->outcome == 0u) return;
    run_screen_put_word(into, ", the agent ");
    run_screen_put_word(into, word_of(run_screen_outcomes, sizeof run_screen_outcomes / sizeof run_screen_outcomes[0], row->outcome));
    if (row->cause == RUN_AGENT_CAUSE_NONE) return;
    run_screen_put_word(into, " (");
    run_screen_put_word(into, word_of(run_screen_causes, sizeof run_screen_causes / sizeof run_screen_causes[0], row->cause));
    run_screen_put_word(into, ")");
}
