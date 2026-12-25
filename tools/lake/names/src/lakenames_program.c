#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "tools/lake/names/lakenames_program.h"

enum { LAKENAMES_EXIT_FOLDER = 3, LAKENAMES_EXIT_OUTPUT = 6 };

static bool write_out(void *context, const char *text, size_t length) {
    (void)context;
    return fwrite(text, 1, length, stdout) == length;
}

int lakenames_program(const ev_application *application, const lakenames_place *places, uint32_t place_count) {
    const lakenames_request request = {application, places, place_count, write_out, NULL};
    const ev_catalog *missing = lakenames_without_folder(&request);
    if (missing != NULL) {
        (void)fprintf(stderr, "lakenames: no folder for the catalog %s\n", missing->name);
        return LAKENAMES_EXIT_FOLDER;
    }
    if (lakenames_print(&request) != LAKENAMES_OK || fflush(stdout) != 0) {
        (void)fputs("lakenames: the output cannot be written\n", stderr);
        return LAKENAMES_EXIT_OUTPUT;
    }
    return 0;
}
