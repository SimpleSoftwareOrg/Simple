#include "apps/factory/discard_rows/discard_rows.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/clone_rows/clone_rows.h"

const char *const discard_rows_environment[DISCARD_ROWS_ENV] = {"LC_ALL=C", "PATH=/usr/bin:/bin"};

static const char *const discard_rows_names[DISCARD_ROWS_COUNT] = {"rm-run", "rm-cache", "rm-brief", "rm-publish"};
static const char *const discard_rows_dirs[DISCARD_ROWS_COUNT] = {"/runs/", "/cache/", "/briefs/", "/publish/"};
static const char *const discard_rows_words[DISCARD_ROWS_TEMPLATES - 1] = {"-rf", "--one-file-system", "--"};
static const char discard_rows_empty[] = "";

static bool put_prefix(char *into, const char *work, const char *dir) {
    size_t head = strlen(work);
    size_t tail = strlen(dir);
    if (head + tail >= DISCARD_ROWS_TEXT_BYTES) return false;
    memcpy(into, work, head);
    memcpy(into + head, dir, tail + 1u);
    return true;
}

static void put_row(const discard_rows_spec *spec, discard_rows *rows, uint32_t row) {
    procd_template *templates = rows->templates[row];
    for (uint32_t index = 0; index + 1u < DISCARD_ROWS_TEMPLATES; index++) {
        templates[index] = (procd_template){.prefix = discard_rows_words[index], .suffix = discard_rows_empty};
    }
    templates[DISCARD_ROWS_TEMPLATES - 1] =
        (procd_template){.prefix = rows->prefixes[row], .suffix = discard_rows_empty, .slot = PROCD_SLOT_UINT};
    rows->rows[row] = (procd_program){.name = discard_rows_names[row], .path = spec->remove, .templates = templates,
                                      .environment = discard_rows_environment,
                                      .template_count = DISCARD_ROWS_TEMPLATES, .env_count = DISCARD_ROWS_ENV};
}

static bool put_rows(const discard_rows_spec *spec, discard_rows *rows) {
    if (spec == NULL || !clone_rows_path_ok(spec->remove) || !clone_rows_path_ok(spec->work)) return false;
    for (uint32_t row = 0; row < DISCARD_ROWS_COUNT; row++) {
        if (!put_prefix(rows->prefixes[row], spec->work, discard_rows_dirs[row])) return false;
        put_row(spec, rows, row);
    }
    return true;
}

bool discard_rows_build(const discard_rows_spec *spec, discard_rows *rows) {
    if (rows == NULL) return false;
    memset(rows, 0, sizeof *rows);
    if (put_rows(spec, rows)) return true;
    memset(rows, 0, sizeof *rows);
    return false;
}
