#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "tools/evnames/evnames_program.h"

enum { EVNAMES_EXIT_FOLDER = 3, EVNAMES_EXIT_OUTPUT = 6, EVNAMES_CATALOGS = 256 };

static bool write_out(void *context, const char *text, size_t length) {
    (void)context;
    return fwrite(text, 1, length, stdout) == length;
}

int32_t evnames_program(const ev_application *application, const evnames_place *places, uint32_t place_count) {
    const evnames_request request = {application, places, place_count, write_out, NULL};
    const ev_catalog *missing = evnames_without_folder(&request);
    if (missing != NULL) {
        (void)fprintf(stderr, "evnames: no folder for the catalog %s\n", missing->name);
        return EVNAMES_EXIT_FOLDER;
    }
    if (evnames_print(&request) != EVNAMES_OK || fflush(stdout) != 0) {
        (void)fputs("evnames: the output cannot be written\n", stderr);
        return EVNAMES_EXIT_OUTPUT;
    }
    return 0;
}

static uint32_t fill_plain(const ev_application *application, const char *folder, evnames_place *places) {
    evnames_request request = {application, places, 0, NULL, NULL};
    for (const ev_catalog *next; request.place_count < EVNAMES_CATALOGS; request.place_count++) {
        next = evnames_without_folder(&request);
        if (next == NULL) break;
        places[request.place_count] = (evnames_place){next, folder};
    }
    return request.place_count;
}

evnames_rc evnames_print_plain(const ev_application *application, const char *folder, evnames_write_fn write, void *context) {
    static evnames_place places[EVNAMES_CATALOGS];
    const evnames_request request = {application, places, fill_plain(application, folder, places), write, context};
    return evnames_print(&request);
}

int32_t evnames_program_plain(const ev_application *application, const char *folder) {
    static evnames_place places[EVNAMES_CATALOGS];
    return evnames_program(application, places, fill_plain(application, folder, places));
}
