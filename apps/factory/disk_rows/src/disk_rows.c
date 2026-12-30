#include "apps/factory/disk_rows/disk_rows.h"

#include <stdint.h>
#include <string.h>

#include "apps/factory/clone_rows/clone_rows.h"

const char disk_rows_program[] = "factory-disk";
const char disk_rows_name[] = "factory-disk-watch";

static const char *const disk_rows_environment[DISK_ROWS_ENV] = {"LC_ALL=C"};
static const char *const disk_rows_own_suffix[DISK_ROWS_OWN_ROOTS] = {":0:1", "/runs:0:1", "/cache:0:1"};
static const char *const disk_rows_refusals[] = {
    NULL,
    "factory: the disk watch cannot use the path of factory-disk or of --dir\n",
    "factory: FACTORY_DISK_ROOTS needs a --dir of at most 53 bytes\n",
    "factory: FACTORY_DISK_ROOTS is too long (at most 1024 bytes)\n",
    "factory: FACTORY_DISK_ROOTS has an empty root part\n",
    "factory: FACTORY_DISK_ROOTS has more than 5 roots\n",
    "factory: FACTORY_DISK_ROOTS has a part that is not PATH:FLOOR:DEPTH with its options\n",
    "factory: FACTORY_DISK_ROOTS repeats a root path\n"};

_Static_assert(sizeof disk_rows_refusals / sizeof disk_rows_refusals[0] == DISK_ROWS_ERR_ROOTS_DUP + 1,
               "every disk_rows error has one refusal line");
_Static_assert(DISK_ROWS_ROOT_WORK == 0 && DISK_ROWS_ROOT_RUNS == 1 && DISK_ROWS_ROOT_CACHE == 2,
               "factory own roots stay at 0, 1 and 2");

enum { WORD_PROGRAM = 0, WORD_COMMAND, WORD_SECONDS, WORD_LIST, WORDS_BEFORE_ROOTS };

enum { TEMPLATE_COMMAND = 0, TEMPLATE_SECONDS, TEMPLATE_LIST };

const char *disk_rows_refusal_text(disk_rows_err err) {
    if (err <= DISK_ROWS_OK || err > DISK_ROWS_ERR_ROOTS_DUP) {
        return NULL;
    }
    return disk_rows_refusals[err];
}

bool disk_rows_beside(const char *scan, char *into, size_t cap) {
    const char *slash = (scan == NULL || into == NULL) ? NULL : strrchr(scan, '/');
    size_t len = strlen(disk_rows_program);
    size_t dir;
    if (slash == NULL) {
        return false;
    }
    dir = (size_t)(slash - scan) + 1u;
    if (dir >= cap || len >= cap - dir) {
        return false;
    }
    memcpy(into, scan, dir);
    memcpy(into + dir, disk_rows_program, len + 1u);
    return true;
}

static size_t disk_rows_bounded_len(const char *text, size_t cap) {
    size_t len = 0u;
    while (len < cap && text[len] != '\0') {
        len++;
    }
    return len;
}

static bool disk_rows_write_own(char *into, const char *work, const char *suffix) {
    size_t work_len = strlen(work);
    size_t suffix_len = strlen(suffix);
    if (work_len >= DISK_ROWS_OWN_BYTES || suffix_len >= DISK_ROWS_OWN_BYTES - work_len) {
        return false;
    }
    memcpy(into, work, work_len);
    memcpy(into + work_len, suffix, suffix_len + 1u);
    return true;
}

static disk_rows_err disk_rows_fill_own(const char *work, disk_rows *rows) {
    if (!clone_rows_path_ok(work)) {
        return DISK_ROWS_ERR_SPEC;
    }
    if (strlen(work) > DISK_ROWS_WORK_MAX) {
        return DISK_ROWS_ERR_WORK_LEN;
    }
    for (uint32_t idx = 0u; idx < DISK_ROWS_OWN_ROOTS; idx++) {
        if (!disk_rows_write_own(rows->own[idx], work, disk_rows_own_suffix[idx])) {
            return DISK_ROWS_ERR_WORK_LEN;
        }
    }
    return DISK_ROWS_OK;
}

static disk_rows_err disk_rows_split_parts(char *cursor, disk_rows *rows, uint32_t *extra) {
    for (;;) {
        char *comma = strchr(cursor, ',');
        size_t part_len = comma == NULL ? strlen(cursor) : (size_t)(comma - cursor);
        if (part_len == 0u) {
            return DISK_ROWS_ERR_ROOTS_EMPTY;
        }
        if (*extra >= DISK_ROWS_EXTRA_MAX) {
            return DISK_ROWS_ERR_ROOTS_COUNT;
        }
        rows->extra[*extra] = cursor;
        (*extra)++;
        if (comma == NULL) {
            return DISK_ROWS_OK;
        }
        *comma = '\0';
        cursor = comma + 1u;
    }
}

static bool disk_rows_plain_text(const char *text, size_t len) {
    for (size_t idx = 0u; idx < len; idx++) {
        if ((unsigned char)text[idx] < ' ') {
            return false;
        }
    }
    return true;
}

static disk_rows_err disk_rows_split_setting(const char *text, disk_rows *rows, uint32_t *extra) {
    size_t len;
    *extra = 0u;
    if (text == NULL || text[0] == '\0') {
        return DISK_ROWS_OK;
    }
    len = disk_rows_bounded_len(text, DISK_ROWS_ROOTS_MAX + 1u);
    if (len > DISK_ROWS_ROOTS_MAX) {
        return DISK_ROWS_ERR_ROOTS_LEN;
    }
    if (!disk_rows_plain_text(text, len)) {
        return DISK_ROWS_ERR_ROOTS_WORD;
    }
    memcpy(rows->setting, text, len + 1u);
    return disk_rows_split_parts(rows->setting, rows, extra);
}

static int32_t disk_rows_append_roots(char **words, int32_t count, disk_rows *rows, uint32_t extra) {
    for (uint32_t idx = 0u; idx < DISK_ROWS_OWN_ROOTS; idx++) {
        words[count] = rows->own[idx];
        count++;
    }
    for (uint32_t idx = 0u; idx < extra; idx++) {
        words[count] = rows->extra[idx];
        count++;
    }
    return count;
}

static bool disk_rows_parse_all(disk_rows *rows, uint32_t extra) {
    char prog[] = "factory-disk";
    char cmd[] = "watch";
    char sec[] = "0";
    char list[] = "none";
    char *words[DISK_WATCH_ROOT_MAX + WORDS_BEFORE_ROOTS];
    int32_t count;
    words[WORD_PROGRAM] = prog;
    words[WORD_COMMAND] = cmd;
    words[WORD_SECONDS] = sec;
    words[WORD_LIST] = list;
    count = disk_rows_append_roots(words, WORDS_BEFORE_ROOTS, rows, extra);
    return disk_watch_cli_parse(count, words, &rows->parsed);
}

static bool disk_rows_same_path(const disk_watch_root_t *first, const disk_watch_root_t *second) {
    return first->path_len == second->path_len && memcmp(first->path, second->path, first->path_len) == 0;
}

static bool disk_rows_check_unique(const disk_watch_args_t *args) {
    for (uint32_t first = 0u; first < args->root_count; first++) {
        for (uint32_t second = first + 1u; second < args->root_count; second++) {
            if (disk_rows_same_path(&args->roots[first], &args->roots[second])) {
                return false;
            }
        }
    }
    return true;
}

static void disk_rows_set_row(const disk_rows_spec *spec, disk_rows *rows, uint32_t total) {
    rows->row = (procd_program){.name = disk_rows_name,
                                .path = spec->disk,
                                .templates = rows->templates,
                                .environment = disk_rows_environment,
                                .template_count = total,
                                .env_count = DISK_ROWS_ENV};
}

static void disk_rows_fill_templates(const disk_rows_spec *spec, disk_rows *rows, uint32_t own, uint32_t extra) {
    uint32_t total = DISK_ROWS_FIXED_HEAD + own + extra;
    rows->templates[TEMPLATE_COMMAND] = (procd_template){.prefix = "watch", .slot = PROCD_SLOT_NONE, .source = PROCD_FROM_REQUEST};
    rows->templates[TEMPLATE_SECONDS] = (procd_template){.slot = PROCD_SLOT_UINT, .source = PROCD_FROM_REQUEST};
    rows->templates[TEMPLATE_LIST] = (procd_template){.slot = PROCD_SLOT_IDENT, .source = PROCD_FROM_REQUEST};
    for (uint32_t idx = 0u; idx < own; idx++) {
        rows->templates[DISK_ROWS_FIXED_HEAD + idx] =
            (procd_template){.prefix = rows->own[idx], .slot = PROCD_SLOT_NONE, .source = PROCD_FROM_REQUEST};
    }
    for (uint32_t idx = 0u; idx < extra; idx++) {
        rows->templates[DISK_ROWS_FIXED_HEAD + own + idx] =
            (procd_template){.prefix = rows->extra[idx], .slot = PROCD_SLOT_NONE, .source = PROCD_FROM_REQUEST};
    }
    disk_rows_set_row(spec, rows, total);
}

static disk_rows_err disk_rows_check_parsed(disk_rows *rows, uint32_t extra) {
    if (!disk_rows_parse_all(rows, extra)) {
        return DISK_ROWS_ERR_ROOTS_WORD;
    }
    if (!disk_rows_check_unique(&rows->parsed)) {
        return DISK_ROWS_ERR_ROOTS_DUP;
    }
    return DISK_ROWS_OK;
}

static bool disk_rows_no_setting(const disk_rows_spec *spec) {
    return spec->roots == NULL || spec->roots[0] == '\0';
}

static disk_rows_err disk_rows_fill(const disk_rows_spec *spec, disk_rows *rows) {
    uint32_t extra = 0u;
    disk_rows_err err;
    if (spec == NULL || !clone_rows_path_ok(spec->disk)) return DISK_ROWS_ERR_SPEC;
    err = disk_rows_fill_own(spec->work, rows);
    if (err == DISK_ROWS_ERR_WORK_LEN && disk_rows_no_setting(spec)) {
        disk_rows_fill_templates(spec, rows, 0u, 0u);
        return DISK_ROWS_OK;
    }
    if (err != DISK_ROWS_OK) return err;
    err = disk_rows_split_setting(spec->roots, rows, &extra);
    if (err != DISK_ROWS_OK) return err;
    err = disk_rows_check_parsed(rows, extra);
    if (err != DISK_ROWS_OK) return err;
    disk_rows_fill_templates(spec, rows, DISK_ROWS_OWN_ROOTS, extra);
    return DISK_ROWS_OK;
}

bool disk_rows_build(const disk_rows_spec *spec, disk_rows *rows) {
    disk_rows_err err;
    if (rows == NULL) {
        return false;
    }
    memset(rows, 0, sizeof *rows);
    err = disk_rows_fill(spec, rows);
    rows->err = err;
    if (err != DISK_ROWS_OK) {
        memset(&rows->row, 0, sizeof rows->row);
        return false;
    }
    return true;
}
