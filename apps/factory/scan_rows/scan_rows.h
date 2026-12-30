#ifndef APPS_FACTORY_SCAN_ROWS_SCAN_ROWS_H
#define APPS_FACTORY_SCAN_ROWS_SCAN_ROWS_H

#include <stdbool.h>

#include "lib/drv/proc/proc.h"

enum {
    SCAN_ROWS_TEMPLATES = 3, SCAN_ROWS_PUBLISH_TEMPLATES = 4, SCAN_ROWS_TEXT_TEMPLATES = 3, SCAN_ROWS_ENV = 1,
    SCAN_ROWS_PATH_MAX = 256, SCAN_ROWS_TEXT_BYTES = SCAN_ROWS_PATH_MAX + 2
};

typedef struct scan_rows_spec {
    const char *scan;
    const char *key_file;
    const char *blobs;
} scan_rows_spec;

typedef struct scan_rows {
    char blob_prefix[SCAN_ROWS_TEXT_BYTES];
    procd_template templates[SCAN_ROWS_PUBLISH_TEMPLATES];
    procd_template text_templates[SCAN_ROWS_TEXT_TEMPLATES];
    procd_program row;
    procd_program publish;
    procd_program text;
} scan_rows;

extern const char scan_rows_program[];
extern const char scan_rows_publish_program[];
extern const char scan_rows_text_program[];

__attribute__((warn_unused_result)) bool scan_rows_build(const scan_rows_spec *spec, scan_rows *rows);

#endif
