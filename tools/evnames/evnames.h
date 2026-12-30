#ifndef TOOLS_EVNAMES_EVNAMES_H
#define TOOLS_EVNAMES_EVNAMES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

typedef enum { EVNAMES_OK = 0, EVNAMES_NO_FOLDER, EVNAMES_OUTPUT } evnames_rc;

typedef bool (*evnames_write_fn)(void *context, const char *text, size_t length);

typedef struct evnames_place {
    const ev_catalog *catalog;
    const char *folder;
} evnames_place;

typedef struct evnames_request {
    const ev_application *application;
    const evnames_place *places;
    uint32_t place_count;
    evnames_write_fn write;
    void *context;
} evnames_request;

__attribute__((warn_unused_result)) const ev_catalog *evnames_without_folder(const evnames_request *request);
__attribute__((warn_unused_result)) evnames_rc evnames_print(const evnames_request *request);

#endif
