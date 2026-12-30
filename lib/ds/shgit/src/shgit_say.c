#include <string.h>

#include "lib/ds/shgit/src/shgit_internal.h"

enum { TEN = 10 };

static const char g_kept[] = "not needed: what you write is kept and checked by itself. To land it: ws done MESSAGE";
static const char g_stash[] = "nothing was put away: your changes are still in the files. To take one back: git restore PATH";
static const char g_stay[] = "not needed: your files stay at one version until you ask. To go to the latest: ws move";
static const char g_alone[] = "not needed: this workspace is yours alone. Nothing was made or changed";
static const char g_pull[] = "there are no pull requests here. To land your changes: ws done MESSAGE";
static const char g_runs[] = "there are no runs to look at here. What the checks say: ws results";
static const char g_build[] = "not needed: every edit is built and tested by itself. What came out: ws results";
static const char g_away[] = "other machines and the network are not reached from here. Say in your answer what you need from there";

static const shgit_say_row g_rows[] = {
    {"git", "add", 0, g_kept},
    {"git", "commit", 0, g_kept},
    {"git", "push", 0, g_kept},
    {"git", "stash", 0, g_stash},
    {"git", "fetch", 0, g_stay},
    {"git", "pull", 0, g_stay},
    {"git", "rebase", 0, g_stay},
    {"git", "worktree", 0, g_alone},
    {"git", "checkout -b", 0, g_alone},
    {"gh", "pr", 0, g_pull},
    {"gh", "run", 0, g_runs},
    {"buck2", "", 126, g_build},
    {"make", "", 126, g_build},
    {"docker", "", 126, g_away},
    {"ssh", "", 126, g_away},
    {"curl", "", 126, g_away},
};

bool shgit_is(core_str_t text, const char *word) {
    return core_str_eq(text, core_str_from_cstr(word));
}

bool shgit_begins(core_str_t text, char byte) {
    return text.len != 0 && text.ptr[0] == byte;
}

core_str_t shgit_behind(core_str_t text, size_t bytes) {
    return bytes == 0 ? text : (core_str_t){text.ptr + bytes, text.len - bytes};
}

void shgit_spend(shgit_run *run, size_t bytes) {
    run->left -= bytes < run->left ? bytes : run->left;
}

void shgit_put(shgit_run *run, core_str_t text) {
    if (run->pieces == SHGIT_PIECES) {
        run->not_ours = true;
        return;
    }
    run->queue[run->pieces] = text;
    run->pieces++;
}

void shgit_put_word(shgit_run *run, const char *text) {
    shgit_put(run, core_str_from_cstr(text));
}

size_t shgit_digits(uint64_t number) {
    size_t width = 1;
    for (; number >= TEN; number /= TEN) width++;
    return width;
}

void shgit_put_number(shgit_run *run, uint64_t number, size_t width) {
    size_t count = shgit_digits(number);
    size_t whole = width > count ? width : count;
    char *text = run->scratch + run->scratch_used;
    if (whole > sizeof run->scratch - run->scratch_used) {
        run->not_ours = true;
        return;
    }
    memset(text, ' ', whole);
    for (size_t index = whole; index > whole - count; index--) {
        text[index - 1u] = "0123456789"[number % TEN];
        number /= TEN;
    }
    run->scratch_used += whole;
    shgit_put(run, (core_str_t){text, whole});
}

void shgit_put_repeat(shgit_run *run, char byte, size_t count) {
    char *text = run->scratch + run->scratch_used;
    if (count == 0) return;
    if (count > sizeof run->scratch - run->scratch_used) {
        run->not_ours = true;
        return;
    }
    memset(text, byte, count);
    run->scratch_used += count;
    shgit_put(run, (core_str_t){text, count});
}

const shgit_say_row *shgit_say_find(core_str_t word, core_str_t verb) {
    if (shgit_is_buck(word)) word = core_str_from_cstr("buck2");
    for (size_t index = 0; index < sizeof g_rows / sizeof g_rows[0]; index++) {
        if (shgit_is(word, g_rows[index].word) && shgit_is(verb, g_rows[index].verb)) return &g_rows[index];
    }
    return NULL;
}

static const shgit_say_row *say_row_of(const shgit_call *call) {
    core_str_t word = call->words[0];
    if (shgit_is(word, "git")) {
        size_t index = shgit_skip_head(call);
        if (index >= call->count) return NULL;
        if (shgit_is(call->words[index], "checkout") && index + 1u < call->count && shgit_is(call->words[index + 1u], "-b")) {
            return shgit_say_find(word, core_str_from_cstr("checkout -b"));
        }
        return shgit_say_find(word, call->words[index]);
    }
    if (shgit_is(word, "gh")) {
        return call->count >= SHGIT_WORDS_WITH_COMMAND ? shgit_say_find(word, call->words[1]) : NULL;
    }
    return shgit_say_find(word, core_str_from_cstr(""));
}

void shgit_say_step(shgit_run *run) {
    const shgit_say_row *row = say_row_of(&run->call);
    if (row == NULL) {
        run->not_ours = true;
        return;
    }
    run->exit_code = row->exit_code;
    run->to_errors = row->exit_code != 0;
    shgit_put_word(run, row->word);
    if (row->verb[0] != '\0') {
        shgit_put_word(run, " ");
        shgit_put_word(run, row->verb);
    }
    shgit_put_word(run, ": ");
    shgit_put_word(run, row->text);
    shgit_put_word(run, "\n");
    run->stage = SHGIT_END;
}
