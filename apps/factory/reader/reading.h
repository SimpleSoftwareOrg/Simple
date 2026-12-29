#ifndef APPS_FACTORY_READER_READING_H
#define APPS_FACTORY_READER_READING_H

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/findingform/findingform.h"

enum { READING_ANSWER_BYTES = 4096 };

typedef enum reading_code {
    READING_APPROVED = 0,
    READING_WRONG_WORDS = 2,
    READING_MUST_REPAIR = 10,
    READING_NOT_SAID = 11,
    READING_OTHER_CHANGE = 12
} reading_code;

typedef struct reading_words {
    core_str_t base;
    core_str_t patch;
    core_str_t text;
} reading_words;

__attribute__((warn_unused_result)) reading_code reading_answer(findingform *form, const reading_words *words, core_buf_t *into);

#endif
