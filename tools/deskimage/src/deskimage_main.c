#include <stdio.h>

#include "tools/deskimage/deskimage.h"

static deskimage_work main_work;

static bool main_write_stdout(void *context, const char *data, size_t size) {
    (void)context;
    if (size == 0u) {
        return true;
    }
    return fwrite(data, 1u, size, stdout) == size;
}

static bool main_write_stderr(void *context, const char *data, size_t size) {
    (void)context;
    if (size == 0u) {
        return true;
    }
    return fwrite(data, 1u, size, stderr) == size;
}

int main(int count, char **arguments) {
    deskimage_work_init(&main_work);
    deskimage_cli_context context = {
        &main_work, {NULL, main_write_stdout}, {NULL, main_write_stderr}};
    int exit_code = deskimage_cli_main(count, arguments, &context);
    if (fflush(stdout) != 0) {
        exit_code = DESKIMAGE_EXIT_ERROR;
    }
    return exit_code;
}
