#include <stdio.h>

#include "tools/design/check/designcheck.h"

static designcheck_state main_state;
static char main_out[DESIGNCHECK_OUT_BYTES];

int main(int count, char **words) {
    designcheck_call call = {.words = words, .count = count, .out = main_out, .out_bytes = sizeof main_out};
    int code = designcheck_command(&call, &main_state);
    FILE *stream = call.to_errors ? stderr : stdout;
    if (fwrite(call.text.ptr, 1u, call.text.len, stream) == call.text.len && fflush(stream) == 0) return code;
    (void)fputs("designcheck: output_not_written: the output could not be written\n", stderr);
    return 2;
}
