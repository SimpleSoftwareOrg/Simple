#ifndef TOOLS_MEASURE_PRINT_MEASUREPRINT_H
#define TOOLS_MEASURE_PRINT_MEASUREPRINT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/fmt/hwline/hwline.h"
#include "lib/mod/measure/catalog/measure_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    MEASUREPRINT_SOURCES = 1024,
    MEASUREPRINT_LINE_BYTES = 2048,
    MEASUREPRINT_OPEN_BYTES = RAWFILE_MIN_GROUP_BYTES + RAWFILE_COMMIT_BYTES
};

typedef enum {
    MEASUREPRINT_GOOD = 0,
    MEASUREPRINT_E_KIND,
    MEASUREPRINT_E_FILE,
    MEASUREPRINT_E_DAMAGED,
    MEASUREPRINT_E_SOURCE,
    MEASUREPRINT_E_ROOM,
    MEASUREPRINT_E_OUTPUT
} measureprint_rc;

typedef struct measureprint_ask {
    ports_kfs_t files;
    core_str_t name;
    core_str_t kind;
    uint64_t after;
    bool (*write)(void *context, const char *text, size_t length);
    void *context;
} measureprint_ask;

typedef struct measureprint_source {
    measure_source told;
    char label[MEASURE_LABEL_MOST];
} measureprint_source;

typedef struct measureprint {
    const measureprint_ask *ask;
    const ev_entry *entry;
    rawfile file;
    rawfile_guard guard;
    uint32_t sources;
    core_buf_t line;
    measureprint_source source[MEASUREPRINT_SOURCES];
    char text[MEASUREPRINT_LINE_BYTES];
    char figures[HWLINE_LONGEST];
    _Alignas(EV_ALIGN) unsigned char window[RAWFILE_MIN_WINDOW_BYTES];
    _Alignas(EV_ALIGN) unsigned char opening[MEASUREPRINT_OPEN_BYTES];
} measureprint;

measureprint_rc measureprint_run(measureprint *print, const measureprint_ask *ask);

#endif
