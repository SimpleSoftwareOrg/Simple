#include <string.h>

#include "lib/ds/shtext/src/shtext_internal.h"

static const char *letter_in(const char *letters, char byte) {
    return byte == '\0' ? NULL : strchr(letters, byte);
}

static bool add_operand(shtext_run *run, core_str_t word) {
    if (run->file_count == SHTEXT_FILES) return false;
    run->call.memory->files[run->file_count].path = word;
    run->file_count++;
    return true;
}

static bool take_valued(shtext_run *run, size_t *index, size_t place) {
    core_str_t word = run->call.words[*index];
    char letter = word.ptr[place];
    core_str_t value = shtext_behind(word, place + 1u);
    if (value.len == 0) {
        if (*index + 1u >= run->call.count) return false;
        *index += 1u;
        value = run->call.words[*index];
    }
    return run->word->take(run, letter, value);
}

static bool read_flag(shtext_run *run, core_str_t word, size_t place) {
    char letter = word.ptr[place];
    const char *flag = letter_in(run->word->flags, letter);
    if (flag == NULL) return false;
    if (letter == 'i' && strcmp(run->word->name, "sed") == 0 && place + 1u != word.len) return false;
    run->flags |= 1u << (size_t)(flag - run->word->flags);
    return true;
}

static bool read_option(shtext_run *run, size_t *index) {
    core_str_t word = run->call.words[*index];
    for (size_t place = 1; place < word.len; place++) {
        if (letter_in(run->word->valued, word.ptr[place]) != NULL) return take_valued(run, index, place);
        if (!read_flag(run, word, place)) return false;
    }
    return true;
}

bool shtext_options(shtext_run *run) {
    bool plain = false;
    bool is_tr = strcmp(run->word->name, "tr") == 0;
    for (size_t index = 1; index < run->call.count; index++) {
        core_str_t word = run->call.words[index];
        if (!plain && shtext_is(word, "--")) {
            plain = true;
            continue;
        }
        if (plain || word.len <= 1u || word.ptr[0] != '-') {
            if (!add_operand(run, word)) return false;
            if (is_tr) plain = true;
            continue;
        }
        if (!read_option(run, &index)) return false;
    }
    return true;
}

void shtext_input_for_none(shtext_run *run) {
    if (run->file_count != 0) return;
    run->call.memory->files[0].path = core_str_from_cstr("-");
    run->file_count = 1;
}

bool shtext_is_plain_files(shtext_run *run) {
    shtext_input_for_none(run);
    return true;
}
