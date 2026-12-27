#include <stdint.h>
#include <stdio.h>

#include "apps/factory/reader/reading.h"

static char main_text[FINDINGFORM_BYTES + 1];
static char main_answer[READING_ANSWER_BYTES];
static findingform main_form;

static int32_t refused(const char *words) {
    fprintf(stderr, "factory-reading: %s\n", words);
    return READING_WRONG_WORDS;
}

int main(int count, char **words) {
    core_buf_t answer;
    if (count != 3) return refused("usage: factory-reading BASE PATCH < READING");
    const size_t bytes = fread(main_text, 1, sizeof main_text, stdin);
    if (ferror(stdin) != 0) return refused("the reading cannot be read");
    core_buf_init(&answer, main_answer, sizeof main_answer);
    const reading_words given = {core_str_from_cstr(words[1]), core_str_from_cstr(words[2]), {main_text, bytes}};
    const reading_code code = reading_answer(&main_form, &given, &answer);
    if (code == READING_WRONG_WORDS) return refused("BASE has 40 and PATCH 64 lowercase hex digits");
    const bool written = fwrite(answer.data, 1, answer.len, stdout) == answer.len && fflush(stdout) == 0;
    if (!written) return refused("the answer cannot be written");
    return (int32_t)code;
}
