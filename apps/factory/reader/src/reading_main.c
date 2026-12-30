#include <stdint.h>
#include <stdio.h>

#include "apps/factory/reader/reading.h"

enum { MAIN_BASE_WORD = 1, MAIN_PATCH_WORD, MAIN_WORDS };

static char main_text[FINDINGFORM_BYTES + 1];
static char main_answer[READING_ANSWER_BYTES];
static findingform main_form;

static int32_t refused(const char *words) {
    fprintf(stderr, "factory-reading: %s\n", words);
    return READING_WRONG_WORDS;
}

int main(int count, char **words) {
    core_buf_t answer;
    if (count != MAIN_WORDS) return refused("usage: factory-reading BASE PATCH < READING");
    const size_t bytes = fread(main_text, 1, sizeof main_text, stdin);
    if (ferror(stdin) != 0) return refused("the reading cannot be read");
    CORE_BUF_START(&answer, main_answer);
    const reading_words given = {core_str_from_cstr(words[MAIN_BASE_WORD]), core_str_from_cstr(words[MAIN_PATCH_WORD]), {main_text, bytes}};
    const reading_code code = reading_answer(&main_form, &given, &answer);
    if (code == READING_WRONG_WORDS) return refused("BASE has 40 and PATCH 64 lowercase hex digits");
    const bool written = fwrite(answer.data, 1, answer.len, stdout) == answer.len && fflush(stdout) == 0;
    if (!written) return refused("the answer cannot be written");
    return (int32_t)code;
}
