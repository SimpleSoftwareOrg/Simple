#ifndef SYSTEMS_OUTSIDE_SHARED_OUTSIDE_STEADY_TESTS_STEADYFX_H
#define SYSTEMS_OUTSIDE_SHARED_OUTSIDE_STEADY_TESTS_STEADYFX_H

#include <stdbool.h>
#include <stddef.h>

enum { STEADYFX_BYTES = 8192 };

typedef size_t (*steadyfx_fn)(unsigned char *bytes, size_t len);

typedef struct steadyfx_text {
    char bytes[STEADYFX_BYTES];
    size_t len;
} steadyfx_text;

extern const char steadyfx_named_row[];

void steadyfx_put(steadyfx_text *text, const char *part);
void steadyfx_icash(steadyfx_text *text, const char *nonce, const char *rows);
void steadyfx_d1(steadyfx_text *text, const char *rows, const char *sql_duration, const char *duration);
__attribute__((warn_unused_result)) bool steadyfx_swap(steadyfx_text *text, const char *from, const char *into);
__attribute__((warn_unused_result)) bool steadyfx_becomes(steadyfx_fn settle, const steadyfx_text *given, const steadyfx_text *expected);

#endif
