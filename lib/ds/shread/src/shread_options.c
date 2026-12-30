#include <string.h>

#include "lib/ds/shread/src/shread_internal.h"

bool shread_is_option(core_str_t word) {
    return word.len > 1 && word.ptr[0] == '-';
}

static const char *letter_in(const char *letters, char byte) {
    return byte == '\0' ? NULL : strchr(letters, byte);
}

static size_t value_place(const shread_run *run, core_str_t word) {
    size_t index = 1;
    while (index < word.len && letter_in(run->word->valued, word.ptr[index]) == NULL) index++;
    return index;
}

enum { OPTION_ALONE = 1, OPTION_AND_VALUE = 2 };

static size_t words_taken(const shread_run *run, core_str_t word) {
    return value_place(run, word) + 1u == word.len ? OPTION_AND_VALUE : OPTION_ALONE;
}

static bool is_count(const shread_run *run, size_t index, core_str_t word) {
    uint64_t number = 0;
    return index == 1 && letter_in(run->word->valued, 'n') != NULL && shread_number(shread_behind(word, 1), &number);
}

static bool read_value(shread_run *run, size_t index, size_t place) {
    core_str_t word = run->call.words[index];
    if (run->letter != '\0') return false;
    run->letter = word.ptr[place];
    run->value = shread_behind(word, place + 1u);
    if (run->value.len != 0) return true;
    if (index + 1u == run->call.count) return false;
    run->value = run->call.words[index + 1u];
    return true;
}

static bool read_option(shread_run *run, size_t index) {
    core_str_t word = run->call.words[index];
    size_t place = value_place(run, word);
    if (is_count(run, index, word)) {
        run->letter = 'n';
        run->value = shread_behind(word, 1);
        return true;
    }
    for (size_t letter = 1; letter < place; letter++) {
        const char *flag = letter_in(run->word->flags, word.ptr[letter]);
        if (flag == NULL) return false;
        run->flags |= 1u << (size_t)(flag - run->word->flags);
    }
    return place == word.len || read_value(run, index, place);
}

bool shread_options(shread_run *run) {
    size_t index = 1;
    while (index < run->call.count) {
        core_str_t word = run->call.words[index];
        if (shread_is(word, "--")) return true;
        if (!shread_is_option(word)) {
            index++;
            continue;
        }
        if (!read_option(run, index)) return false;
        index += words_taken(run, word);
    }
    return true;
}

bool shread_operand(const shread_run *run, shread_operands *operands, core_str_t *word) {
    while (operands->index < run->call.count) {
        *word = run->call.words[operands->index];
        if (operands->plain || !shread_is_option(*word)) {
            operands->index++;
            operands->given++;
            return true;
        }
        operands->plain = shread_is(*word, "--");
        operands->index += operands->plain ? 1u : words_taken(run, *word);
    }
    return false;
}

bool shread_next(shread_run *run, const char *otherwise) {
    if (shread_operand(run, &run->operands, &run->name)) return true;
    if (run->operands.given != 0) return false;
    run->operands.given = 1;
    run->bare = true;
    run->name = core_str_from_cstr(otherwise);
    return true;
}
