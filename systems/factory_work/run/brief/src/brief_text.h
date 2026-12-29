#ifndef SYSTEMS_FACTORY_WORK_RUN_BRIEF_SRC_BRIEF_TEXT_H
#define SYSTEMS_FACTORY_WORK_RUN_BRIEF_SRC_BRIEF_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/brief/brief.h"

enum { BRIEF_DIGITS_MAX = 20, BRIEF_RADIX = 10, BRIEF_BYTE_MASK = 255, BRIEF_DEL = 127, BRIEF_CHARACTER_MAX = 4 };

typedef struct brief_writer {
    char *text;
    size_t used;
    size_t cap;
    bool full;
} brief_writer;

void brief_put(brief_writer *writer, const char *bytes, size_t len);
void brief_put_text(brief_writer *writer, const char *text);
void brief_put_clean(brief_writer *writer, const char *bytes, size_t len);
void brief_put_number(brief_writer *writer, uint64_t number);
__attribute__((warn_unused_result)) size_t brief_trimmed(const char *bytes, size_t len);
__attribute__((warn_unused_result)) bool brief_shows(const char *bytes, size_t len);
__attribute__((warn_unused_result)) size_t brief_line_stop(const char *bytes, size_t len);
void brief_quote(brief_writer *writer, const char *bytes, size_t len);
__attribute__((warn_unused_result)) size_t brief_items(brief_writer *writer, const char *body, const brief_done *done);

#endif
