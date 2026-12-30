#include "apps/factory/root/tests/again_watch.h"

#include <stddef.h>
#include <string.h>

typedef struct watch_words {
    char text[AGAIN_WATCH_WORDS];
} watch_words;

typedef struct watch_row {
    const char *program;
    const char *word;
    char letter;
    char reserved[7];
} watch_row;

static const watch_row rows[] = {
    {.program = "docker", .word = "--name=factory-harvest-", .letter = 'H'},
    {.program = "docker", .word = "run", .letter = 'A'},
    {.program = "docker", .word = "kill", .letter = 'K'},
    {.program = "docker", .word = "rm", .letter = 'X'},
    {.program = "gh", .word = "number=", .letter = 'i'},
    {.program = "gh", .word = "list", .letter = 'l'},
    {.program = "gh", .word = "GET", .letter = 'f'},
    {.program = "gh", .word = "POST", .letter = 'm'},
    {.program = "gh", .word = "pr", .letter = 'c'},
    {.program = "git", .word = "ls-remote", .letter = 'e'},
    {.program = "git", .word = "diff-tree", .letter = 'T'},
    {.program = "git", .word = "--cached", .letter = 'D'},
    {.program = "git", .word = "clone", .letter = 'C'},
    {.program = "git", .word = "sparse-checkout", .letter = 'p'},
    {.program = "git", .word = "switch", .letter = 'w'},
    {.program = "git", .word = "remote", .letter = 'u'},
    {.program = "git", .word = "rev-parse", .letter = 'h'},
    {.program = "git", .word = "cat-file", .letter = 'r'},
    {.program = "git", .word = "show", .letter = 'r'},
    {.program = "git", .word = "submodule", .letter = 'g'},
    {.program = "git", .word = "apply", .letter = 'a'},
    {.program = "git", .word = "commit", .letter = 'M'},
    {.program = "git", .word = "push", .letter = 'P'},
    {.program = "du", .word = "-s", .letter = 's'},
    {.program = "install", .word = "-m", .letter = 'b'},
    {.program = "factory-scan", .word = "--plain", .letter = 'n'},
    {.program = "factory-scan", .word = "", .letter = 'S'},
    {.program = "factory-said", .word = "", .letter = 'W'},
};

static pproc_sys_t table;
static const char *hidden;
static char steps[AGAIN_WATCH_STEPS];
static watch_words words_of[AGAIN_WATCH_LETTERS];
static uint32_t used;
static uint32_t leaks;

void again_watch_cut(void) {
    memset(steps, 0, sizeof steps);
    memset(words_of, 0, sizeof words_of);
    used = 0;
}

void again_watch_reset(const char *secret) {
    hidden = secret;
    leaks = 0;
    again_watch_cut();
}

static bool has_word(char *const words[], const char *want) {
    size_t length = strlen(want);
    for (uint32_t index = 1; words[index] != NULL; index++) {
        if (strncmp(words[index], want, length) == 0) return true;
    }
    return false;
}

static const char *name_of(const char *path) {
    const char *last = strrchr(path, '/');
    return last == NULL ? path : last + 1;
}

static bool names_the_list(char *const words[]) {
    for (uint32_t index = 1; words[index] != NULL; index++) {
        if (strstr(words[index], ":tools/guard/files.tsv") != NULL) return true;
    }
    return false;
}

static char letter_of(const char *path, char *const words[]) {
    if (names_the_list(words)) return 'G';
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        if (strcmp(rows[index].program, name_of(path)) == 0 && has_word(words, rows[index].word)) return rows[index].letter;
    }
    return '?';
}

static uint32_t hidden_in(char *const words[]) {
    uint32_t found = 0;
    for (uint32_t index = 0; words[index] != NULL; index++) {
        if (strstr(words[index], hidden) != NULL) found++;
    }
    return found;
}

static void keep_words(char *into, char *const words[]) {
    size_t length = 0;
    memset(into, 0, AGAIN_WATCH_WORDS);
    for (uint32_t index = 1; words[index] != NULL; index++) {
        size_t more = strlen(words[index]);
        if (length + more + 2u > AGAIN_WATCH_WORDS) return;
        memcpy(into + length, words[index], more);
        into[length + more] = '\n';
        length += more + 1u;
    }
}

static int64_t watch_execve(void *ctx, const char *path, char *const argv[], char *const envp[]) {
    char letter = letter_of(path, argv);
    if (used + 1u < sizeof steps) {
        steps[used] = letter;
        used++;
    }
    keep_words(words_of[(unsigned char)letter % AGAIN_WATCH_LETTERS].text, argv);
    leaks += hidden_in(argv) + hidden_in(envp);
    return simproc_sys_execve(ctx, path, argv, envp);
}

const pproc_sys_t *again_watch_table(void) {
    table = *simproc_table();
    table.execve = watch_execve;
    return &table;
}

const char *again_watch_steps(void) {
    return steps;
}

uint32_t again_watch_count(char letter) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < used; index++) count += steps[index] == letter ? 1u : 0u;
    return count;
}

const char *again_watch_words(char letter) {
    return words_of[(unsigned char)letter % AGAIN_WATCH_LETTERS].text;
}

uint32_t again_watch_leaks(void) {
    return leaks;
}
