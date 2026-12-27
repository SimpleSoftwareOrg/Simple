#include <stdio.h>

#include "tools/design/step/designstep.h"

static designstep_state main_state;
static char main_out[DESIGNSTEP_REPORT_BYTES];

int main(int count, char **words) {
    designstep_call call = {.words = words, .count = count, .out = main_out, .out_bytes = sizeof main_out};
    int code = designstep_command(&call, &main_state);
    if (call.text.len == 0u) return code;
    FILE *stream = call.to_errors ? stderr : stdout;
    if (fwrite(call.text.ptr, 1u, call.text.len, stream) == call.text.len && fflush(stream) == 0) return code;
    return 2;
}
