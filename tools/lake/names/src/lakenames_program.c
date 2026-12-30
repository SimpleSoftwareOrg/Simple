#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "tools/lake/names/lakenames_program.h"

enum { LAKENAMES_EXIT_FOLDER = 3, LAKENAMES_EXIT_OUTPUT = 6, LAKENAMES_CATALOGS = 256 };

static bool write_out(void *context, const char *text, size_t length) {
    (void)context;
    return fwrite(text, 1, length, stdout) == length;
}

int32_t lakenames_program(const ev_application *application, const lakenames_place *places, uint32_t place_count) {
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

static uint32_t fill_plain(const ev_application *application, const char *folder, lakenames_place *places) {
    lakenames_request request = {application, places, 0, NULL, NULL};
    for (const ev_catalog *next; request.place_count < LAKENAMES_CATALOGS; request.place_count++) {
        next = lakenames_without_folder(&request);
        if (next == NULL) break;
        places[request.place_count] = (lakenames_place){next, folder};
    }
    return request.place_count;
}

lakenames_rc lakenames_print_plain(const ev_application *application, const char *folder, lakenames_write_fn write, void *context) {
    static lakenames_place places[LAKENAMES_CATALOGS];
    const lakenames_request request = {application, places, fill_plain(application, folder, places), write, context};
    return lakenames_print(&request);
}

int32_t lakenames_program_plain(const ev_application *application, const char *folder) {
    static lakenames_place places[LAKENAMES_CATALOGS];
    return lakenames_program(application, places, fill_plain(application, folder, places));
}
