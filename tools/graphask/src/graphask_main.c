#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "tools/graphask/graphask.h"

static graphask_state main_state;

static bool write_stdout(void *context, const char *bytes, size_t length) {
    FILE *stream = context;
    return fwrite(bytes, 1u, length, stream) == length;
}

int main(int count, char **words) {
    graphask_writer out = {stdout, write_stdout};
    int status = graphask_command(&main_state, count, (const char *const *)words, &out);
    if (status == GRAPHASK_OK && fflush(stdout) != 0) {
        (void)fputs("graphask: cannot flush output\n", stderr);
        return GRAPHASK_EXIT_OUTPUT;
    }
    if (status != GRAPHASK_OK) {
        (void)fprintf(stderr, "graphask: %s\n", graphask_error(&main_state));
    }
    return status;
}
