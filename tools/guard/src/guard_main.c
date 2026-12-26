#include <stdio.h>

#include "tools/guard/guard.h"

static guard_work main_work;

static bool print_line(void *context, core_str_t text) {
    FILE *stream = context;
    return fwrite(text.ptr, 1, text.len, stream) == text.len && fputc('\n', stream) != EOF && fflush(stream) == 0;
}

int main(int count, char **words) {
    const guard_sinks sinks = {.out = {stdout, print_line}, .err = {stderr, print_line}};
    return guard_run(&main_work, count, words, &sinks);
}
