#ifndef TOOLS_LAKE_NAMES_LAKENAMES_H
#define TOOLS_LAKE_NAMES_LAKENAMES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

typedef enum { LAKENAMES_OK = 0, LAKENAMES_NO_FOLDER, LAKENAMES_OUTPUT } lakenames_rc;

typedef bool (*lakenames_write_fn)(void *context, const char *text, size_t length);

typedef struct lakenames_place {
    const ev_catalog *catalog;
    const char *folder;
} lakenames_place;

typedef struct lakenames_request {
    const ev_application *application;
    const lakenames_place *places;
    uint32_t place_count;
    lakenames_write_fn write;
    void *context;
} lakenames_request;

__attribute__((warn_unused_result)) const ev_catalog *lakenames_without_folder(const lakenames_request *request);
__attribute__((warn_unused_result)) lakenames_rc lakenames_print(const lakenames_request *request);

#endif
