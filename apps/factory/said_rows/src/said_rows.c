#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "apps/factory/clone_rows/clone_rows.h"
#include "apps/factory/said_rows/said_rows.h"

const char said_rows_program[] = "factory-said";

static const char *const said_environment[SAID_ROWS_ENV] = {"LC_ALL=C"};

bool said_rows_beside(const char *scan, char *into, size_t cap) {
    const char *slash = scan == NULL ? NULL : strrchr(scan, '/');
    size_t dir;
    if (slash == NULL) return false;
    dir = (size_t)(slash - scan) + 1u;
    if (dir + strlen(said_rows_program) >= cap) return false;
    memcpy(into, scan, dir);
    memcpy(into + dir, said_rows_program, strlen(said_rows_program) + 1u);
    return true;
}

enum { SAID_KEY_FILE = 0, SAID_BLOBS, SAID_OUTPUT };

bool said_rows_build(const said_rows_spec *spec, said_rows *rows) {
    size_t len;
    if (rows == NULL) return false;
    memset(rows, 0, sizeof *rows);
    if (spec == NULL || !clone_rows_path_ok(spec->said) || !clone_rows_path_ok(spec->key_file)) return false;
    if (!clone_rows_path_ok(spec->blobs)) return false;
    len = strlen(spec->blobs);
    memcpy(rows->blob_prefix, spec->blobs, len);
    rows->blob_prefix[len] = '/';
    rows->templates[SAID_KEY_FILE] = (procd_template){.prefix = spec->key_file};
    rows->templates[SAID_BLOBS] = (procd_template){.prefix = spec->blobs};
    rows->templates[SAID_OUTPUT] = (procd_template){.prefix = rows->blob_prefix, .slot = PROCD_SLOT_IDENT};
    rows->row = (procd_program){.name = said_rows_program, .path = spec->said, .templates = rows->templates,
                                .environment = said_environment, .template_count = SAID_ROWS_TEMPLATES,
                                .env_count = SAID_ROWS_ENV};
    return true;
}
