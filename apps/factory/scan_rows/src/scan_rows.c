#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "apps/factory/scan_rows/scan_rows.h"

const char scan_rows_program[] = "factory-scan";

static const char *const scan_environment[SCAN_ROWS_ENV] = {"LC_ALL=C"};

static bool path_ok(const char *path) {
    size_t len = 0;
    if (path == NULL || path[0] != '/') return false;
    while (len <= SCAN_ROWS_PATH_MAX && path[len] != '\0') len++;
    return len > 1u && len <= SCAN_ROWS_PATH_MAX;
}

bool scan_rows_build(const scan_rows_spec *spec, scan_rows *rows) {
    size_t len;
    if (rows == NULL) return false;
    memset(rows, 0, sizeof *rows);
    if (spec == NULL || !path_ok(spec->scan) || !path_ok(spec->key_file) || !path_ok(spec->blobs)) return false;
    len = strlen(spec->blobs);
    memcpy(rows->blob_prefix, spec->blobs, len);
    rows->blob_prefix[len] = '/';
    rows->templates[0] = (procd_template){.prefix = spec->key_file};
    rows->templates[1] = (procd_template){.prefix = rows->blob_prefix, .slot = PROCD_SLOT_IDENT};
    rows->templates[2] = rows->templates[1];
    rows->row = (procd_program){.name = scan_rows_program, .path = spec->scan, .templates = rows->templates,
                                .environment = scan_environment, .template_count = SCAN_ROWS_TEMPLATES,
                                .env_count = SCAN_ROWS_ENV};
    return true;
}
