#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_STEADY_SRC_OUTSIDE_STEADY_INTERNAL_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_STEADY_SRC_OUTSIDE_STEADY_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>

typedef struct steady_span {
    size_t from;
    size_t len;
} steady_span;

typedef struct steady_reader {
    const unsigned char *bytes;
    size_t len;
    size_t place;
    bool broken;
} steady_reader;

void steady_text(steady_reader *reader, const char *text);
void steady_word(steady_reader *reader);
void steady_pass_digits(steady_reader *reader);
__attribute__((warn_unused_result)) steady_span steady_digits(steady_reader *reader);
__attribute__((warn_unused_result)) steady_span steady_number(steady_reader *reader);
__attribute__((warn_unused_result)) bool steady_ended(const steady_reader *reader);
__attribute__((warn_unused_result)) size_t steady_zero(unsigned char *bytes, size_t len, steady_span value);

#endif
