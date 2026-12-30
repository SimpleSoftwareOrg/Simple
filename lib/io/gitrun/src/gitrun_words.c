#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/base/core/units.h"
#include "lib/io/gitrun/src/gitrun_parts.h"

static const char refs_folder[] = "refs/";
static const char lock_ending[] = ".lock";

enum { LOCK_ENDING_BYTES = sizeof lock_ending - 1, NAME_LEAST_BYTES = sizeof refs_folder, PATH_LEAST_BYTES = 2 };

static bool span_fits(const gitrun *git, const core_str_t *parts, size_t count, size_t *total_out) {
    size_t room = GITRUN_TEXT_BYTES - git->text_used;
    size_t total = 0;
    for (size_t index = 0; index < count; index++) {
        if (parts[index].len >= room - total) {
            return false;
        }
        total += parts[index].len;
    }
    *total_out = total;
    return true;
}

static void word_parts(gitrun *git, gitrun_list *list, const core_str_t *parts, size_t count) {
    size_t total = 0;
    if (list->count >= GITRUN_WORDS - 1u || !span_fits(git, parts, count, &total)) {
        git->words_fit = false;
        return;
    }
    char *start = git->text + git->text_used;
    for (size_t index = 0; index < count; index++) {
        if (parts[index].len > 0) {
            memcpy(git->text + git->text_used, parts[index].ptr, parts[index].len);
            git->text_used += parts[index].len;
        }
    }
    git->text[git->text_used] = '\0';
    git->text_used += 1u;
    list->words[list->count] = start;
    list->count += 1u;
    list->words[list->count] = NULL;
}

void gitrun_word_span(gitrun *git, gitrun_list *list, core_str_t first, core_str_t second) {
    core_str_t parts[2] = {first, second};
    word_parts(git, list, parts, sizeof parts / sizeof parts[0]);
}

void gitrun_word(gitrun *git, gitrun_list *list, const char *first, const char *second) {
    core_str_t parts[2] = {core_str_from_cstr(first), core_str_from_cstr(second)};
    word_parts(git, list, parts, sizeof parts / sizeof parts[0]);
}

void gitrun_word_all(gitrun *git, gitrun_list *list, const core_str_t *parts, size_t count) {
    word_parts(git, list, parts, count);
}

void gitrun_env_date(gitrun *git, const char *prefix, uint64_t seconds) {
    static const char hex_digits[] = "0123456789";
    char digits[24];
    size_t index = sizeof digits - 1u;
    digits[index] = '\0';
    do {
        index -= 1u;
        digits[index] = hex_digits[seconds % CORE_DECIMAL_BASE];
        seconds /= CORE_DECIMAL_BASE;
    } while (seconds != 0u);
    core_str_t parts[3] = {
        core_str_from_cstr(prefix),
        core_str_from_cstr(digits + index),
        core_str_from_cstr(" +0000"),
    };
    gitrun_word_all(git, &git->environment, parts, sizeof parts / sizeof parts[0]);
}

static void add_common_arguments(gitrun *git) {
    static const char *const settings[] = {
        "core.hooksPath=/dev/null",
        "core.fsmonitor=false",
        "core.attributesFile=/dev/null",
        "core.autocrlf=false",
        "core.eol=lf",
        "i18n.commitEncoding=UTF-8",
    };
    gitrun_word(git, &git->arguments, git->setup.program, "");
    for (size_t index = 0; index < sizeof settings / sizeof settings[0]; index++) {
        gitrun_word(git, &git->arguments, "-c", "");
        gitrun_word(git, &git->arguments, settings[index], "");
    }
}

static void add_common_environment(gitrun *git) {
    gitrun_word(git, &git->environment, "PATH=/usr/bin:/bin", "");
    gitrun_word(git, &git->environment, "LC_ALL=C", "");
    gitrun_word(git, &git->environment, "HOME=/nonexistent", "");
    gitrun_word(git, &git->environment, "GIT_DIR=", git->setup.home);
    gitrun_word(git, &git->environment, "GIT_CONFIG_NOSYSTEM=1", "");
    gitrun_word(git, &git->environment, "GIT_CONFIG_GLOBAL=/dev/null", "");
    gitrun_word(git, &git->environment, "GIT_TERMINAL_PROMPT=0", "");
    gitrun_word(git, &git->environment, "GIT_NO_REPLACE_OBJECTS=1", "");
    gitrun_word(git, &git->environment, "GIT_NO_LAZY_FETCH=1", "");
    gitrun_word(git, &git->environment, "GIT_OPTIONAL_LOCKS=0", "");
    gitrun_word(git, &git->environment, "GIT_ATTR_NOSYSTEM=1", "");
    gitrun_word(git, &git->environment, "GIT_ATTR_SOURCE=4b825dc642cb6eb9a060e54bf8d69288fbee4904", "");
}

void gitrun_begin(gitrun *git) {
    git->arguments.count = 0u;
    git->arguments.words[0] = NULL;
    git->environment.count = 0u;
    git->environment.words[0] = NULL;
    git->text_used = 0u;
    git->input = (core_str_t){NULL, 0u};
    git->output_used = 0u;
    git->said_used = 0u;
    git->code = 0;
    git->words_fit = true;
    git->said[0] = '\0';
    add_common_arguments(git);
    add_common_environment(git);
}

bool gitrun_hex_ok(const char *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        unsigned char byte = (unsigned char)bytes[index];
        bool digit = byte >= '0' && byte <= '9';
        bool letter = byte >= 'a' && byte <= 'f';
        if (!digit && !letter) {
            return false;
        }
    }
    return true;
}

bool gitrun_id_from(core_str_t text, gitrun_id *out_id) {
    if (out_id == NULL) {
        return false;
    }
    memset(out_id, 0, sizeof *out_id);
    if (text.ptr == NULL || text.len != GITRUN_ID_BYTES || !gitrun_hex_ok(text.ptr, GITRUN_ID_BYTES)) {
        return false;
    }
    memcpy(out_id->hex, text.ptr, GITRUN_ID_BYTES);
    out_id->hex[GITRUN_ID_BYTES] = '\0';
    return true;
}

bool gitrun_id_ok(const gitrun_id *identifier, bool allow_zero) {
    if (identifier == NULL || identifier->hex[GITRUN_ID_BYTES] != '\0') {
        return false;
    }
    if (!gitrun_hex_ok(identifier->hex, GITRUN_ID_BYTES)) {
        return false;
    }
    if (allow_zero) {
        return true;
    }
    for (size_t index = 0; index < GITRUN_ID_BYTES; index++) {
        if (identifier->hex[index] != '0') {
            return true;
        }
    }
    return false;
}

static bool name_char_ok(unsigned char byte) {
    bool alpha = (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z');
    bool digit = byte >= '0' && byte <= '9';
    bool mark = byte == '.' || byte == '_' || byte == '/' || byte == '-';
    return alpha || digit || mark;
}

static bool name_pair_bad(char previous, char current) {
    bool dots = previous == '.' && current == '.';
    bool slashes = previous == '/' && current == '/';
    bool hidden = previous == '/' && current == '.';
    return dots || slashes || hidden;
}

static bool name_tail_ok(core_str_t name) {
    char last = name.ptr[name.len - 1u];
    if (last == '/' || last == '.') {
        return false;
    }
    return memcmp(name.ptr + name.len - LOCK_ENDING_BYTES, lock_ending, LOCK_ENDING_BYTES) != 0;
}

bool gitrun_name_ok(core_str_t name) {
    if (name.ptr == NULL || name.len < NAME_LEAST_BYTES || name.len > GITRUN_NAME_BYTES) {
        return false;
    }
    if (!core_str_starts_with(name, core_str_from_cstr(refs_folder)) || !name_tail_ok(name)) {
        return false;
    }
    for (size_t index = 0; index < name.len; index++) {
        if (!name_char_ok((unsigned char)name.ptr[index])) {
            return false;
        }
        if (index > 0u && name_pair_bad(name.ptr[index - 1u], name.ptr[index])) {
            return false;
        }
    }
    return true;
}

bool gitrun_path_ok(const char *path) {
    size_t length = 0u;
    if (path == NULL || path[0] != '/') {
        return false;
    }
    while (length <= GITRUN_PATH_BYTES && path[length] != '\0') {
        length += 1u;
    }
    return length >= PATH_LEAST_BYTES && length <= GITRUN_PATH_BYTES;
}

bool gitrun_person_ok(core_str_t text) {
    if (text.ptr == NULL || text.len == 0u || text.len > GITRUN_PERSON_BYTES) {
        return false;
    }
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (core_ascii_control(byte) || byte == '<' || byte == '>') {
            return false;
        }
    }
    return true;
}

bool gitrun_message_ok(core_str_t text) {
    if (text.ptr == NULL || text.len == 0u || text.len > GITRUN_MESSAGE_BYTES) {
        return false;
    }
    return memchr(text.ptr, '\0', text.len) == NULL;
}
