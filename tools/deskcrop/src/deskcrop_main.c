#include <stdio.h>

#include "tools/deskcrop/deskcrop.h"

static deskcrop_work main_work;

static bool main_write_stdout(void *context, core_str_t line) {
    (void)context;
    if (line.len > 0u && fwrite(line.ptr, 1u, line.len, stdout) != line.len) {
        return false;
    }
    return fputc('\n', stdout) != EOF;
}

static bool main_write_stderr(void *context, core_str_t line) {
    (void)context;
    if (line.len > 0u && fwrite(line.ptr, 1u, line.len, stderr) != line.len) {
        return false;
    }
    return fputc('\n', stderr) != EOF;
}

int main(int count, char **arguments) {
    deskcrop_context context;
    int32_t exit_code;
    context.work = &main_work;
    context.out_sink = (deskcrop_sink){NULL, main_write_stdout};
    context.err_sink = (deskcrop_sink){NULL, main_write_stderr};
    exit_code = deskcrop_cli_main((int32_t)count, arguments, &context);
    if (fflush(stdout) != 0) {
        exit_code = DESKCROP_EXIT_ERROR;
    }
    return (int)exit_code;
}
