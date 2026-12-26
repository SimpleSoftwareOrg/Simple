#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "tools/guard/guard.h"

enum { WORDS = 5, OLD_WORD = 1, NEW_WORD, OPTION_WORD, FILE_WORD };

static void say(const guard_sinks *sinks, const char *text) {
    (void)sinks->err.line(sinks->err.context, core_str_from_cstr(text));
}

static bool read_paths(guard_work *work, const char *path, core_str_t *paths) {
    FILE *file = fopen(path, "rb");
    bool whole;
    if (file == NULL) return false;
    *paths = (core_str_t){work->paths, fread(work->paths, 1, sizeof work->paths, file)};
    whole = ferror(file) == 0 && paths->len <= GUARD_PATHS_BYTES;
    return fclose(file) == 0 && whole;
}

static int32_t run(guard_work *work, guard_change *change, const char *file, const guard_sinks *sinks) {
    guard_result result;
    if (!read_paths(work, file, &change->paths)) {
        say(sinks, "guard: the list of changed paths cannot be read or is over 4 MiB; no answer, so the owner must agree");
        return GUARD_NO_ANSWER;
    }
    result = guard_look(work, change);
    if (guard_print(work, change, &result, sinks)) return result.exit;
    say(sinks, "guard: the output cannot be written; no answer, so the owner must agree");
    return GUARD_NO_ANSWER;
}

int32_t guard_run(guard_work *work, int32_t count, char *const *words, const guard_sinks *sinks) {
    int32_t result = GUARD_NO_ANSWER;
    int64_t before;
    int64_t after;
    guard_change change = {.before = guard_folder(&before), .after = guard_folder(&after)};
    if (count != WORDS || strcmp(words[OPTION_WORD], "--changed") != 0) {
        say(sinks, "usage: guard OLD NEW --changed FILE");
        return GUARD_NO_ANSWER;
    }
    before = guard_folder_open(words[OLD_WORD]);
    after = guard_folder_open(words[NEW_WORD]);
    if (before >= 0 && after >= 0) {
        result = run(work, &change, words[FILE_WORD], sinks);
    } else {
        say(sinks, "guard: one of the two folders cannot be read; no answer, so the owner must agree");
    }
    guard_folder_close(before);
    guard_folder_close(after);
    return result;
}
