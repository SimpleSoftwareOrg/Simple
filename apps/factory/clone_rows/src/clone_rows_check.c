#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/clone_rows/clone_rows.h"

const char *const clone_rows_programs[CLONE_ROWS_STEPS] = {"git-clone", "git-sparse", "git-switch", "git-unremote",
                                                           "git-base", "du-size", "git-gate", "git-follow",
                                                           "git-follow-diff"};
const char *const clone_rows_environment[CLONE_ROWS_ENV_COUNT] = {
    "LC_ALL=C", "PATH=/usr/bin:/bin", "GIT_CONFIG_NOSYSTEM=1", "GIT_CONFIG_GLOBAL=/dev/null", "GIT_TERMINAL_PROMPT=0"};

static const char clone_rows_dot[] = ".";
static const char clone_rows_dots[] = "..";

static bool path_char(unsigned char letter) {
    if (letter >= 'a' && letter <= 'z') return true;
    if (letter >= 'A' && letter <= 'Z') return true;
    if (letter >= '0' && letter <= '9') return true;
    return letter == '.' || letter == '_' || letter == '-';
}

static bool same_word(const char *text, size_t len, const char *word) {
    return len == strlen(word) && memcmp(text, word, len) == 0;
}

static bool segment_ok(const char *text, size_t len) {
    return len > 0u && !same_word(text, len, clone_rows_dot) && !same_word(text, len, clone_rows_dots);
}

static size_t bounded_len(const char *text, size_t cap) {
    size_t len = 0;
    while (len < cap && text[len] != '\0') len++;
    return len;
}

bool clone_rows_path_ok(const char *path) {
    size_t len;
    size_t begin = 1;
    if (path == NULL || path[0] != '/') return false;
    len = bounded_len(path, CLONE_ROWS_PATH_MAX + 1u);
    if (len > CLONE_ROWS_PATH_MAX) return false;
    for (size_t index = 1; index <= len; index++) {
        if (index < len && path_char((unsigned char)path[index])) continue;
        if (index < len && path[index] != '/') return false;
        if (!segment_ok(path + begin, index - begin)) return false;
        begin = index + 1u;
    }
    return true;
}

static bool repository_part_ok(const char *text, size_t len) {
    if (len == 0u || text[0] == '-' || text[0] == '.') return false;
    for (size_t index = 0; index < len; index++) {
        if (!path_char((unsigned char)text[index])) return false;
    }
    return true;
}

bool clone_rows_repository_ok(const char *repository) {
    size_t len = repository == NULL ? 0u : bounded_len(repository, CLONE_ROWS_REPOSITORY_MAX + 1u);
    size_t owner = 0;
    if (len == 0u || len > CLONE_ROWS_REPOSITORY_MAX) return false;
    while (owner < len && repository[owner] != '/') owner++;
    if (owner == len) return false;
    return repository_part_ok(repository, owner) && repository_part_ok(repository + owner + 1u, len - owner - 1u);
}

bool clone_rows_spec_ok(const clone_rows_spec *spec) {
    if (spec == NULL) return false;
    if (!clone_rows_path_ok(spec->git) || !clone_rows_path_ok(spec->usage)) return false;
    if (!clone_rows_path_ok(spec->mirror) || !clone_rows_path_ok(spec->hooks)) return false;
    return (spec->gate == NULL || clone_rows_path_ok(spec->gate)) && clone_rows_path_ok(spec->blobs);
}
