#include "apps/factory/keyfiles/factory_leaks.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/clone_rows/clone_rows.h"
#include "apps/factory/leaks/leaks_rules.h"
#include "apps/factory/leaks/leaks_said.h"
#include "apps/factory/leaks/leaks_scan.h"

enum { LEAKS_FILES = 3, LEAKS_STEP = 4096 };

typedef struct leaks_file {
    const char *name;
    const unsigned char *bytes;
    size_t len;
} leaks_file;

static char leaks_path_room[CLONE_ROWS_PATH_MAX + 1];
static char leaks_step[LEAKS_STEP];

static const char leaks_refused[] =
    "factory: FACTORY_SCAN_FILE must be the factory-scan of apps/factory/leaks of this build, with its factory-said and leaks.toml "
    "beside it, for both engines; the program of apps/factory/scan alone is no longer enough: put it beside them as "
    "factory-scan-key (apps/factory/leaks/README.md)\n";

static bool leaks_path(const char *scan, const char *name, char *path) {
    const char *slash = scan == NULL ? NULL : strrchr(scan, '/');
    size_t dir = slash == NULL ? 0u : (size_t)(slash - scan) + 1u;
    size_t len = strlen(name);
    if (dir == 0u || dir + len > CLONE_ROWS_PATH_MAX) return false;
    memcpy(path, scan, dir);
    memcpy(path + dir, name, len + 1u);
    return true;
}

static bool leaks_bytes(const factory_model_port *port, int64_t descriptor, const leaks_file *file) {
    size_t done = 0;
    for (size_t round = 0; round <= file->len; round++) {
        int64_t got = port->sys->read(port->ctx, descriptor, leaks_step, sizeof leaks_step);
        if (got == 0) return done == file->len;
        if (got < 0 || (uint64_t)got > sizeof leaks_step || (uint64_t)got > file->len - done) return false;
        if (memcmp(file->bytes + done, leaks_step, (size_t)got) != 0) return false;
        done += (size_t)got;
    }
    return false;
}

static bool leaks_same(const factory_model_port *port, const char *path, const leaks_file *file) {
    int64_t descriptor = port->sys->open_read(port->ctx, path);
    bool same;
    if (descriptor < 0) return false;
    same = leaks_bytes(port, descriptor, file);
    port->sys->close(port->ctx, descriptor);
    return same;
}

const char *factory_leaks_refusal(const factory_model_port *port, const char *scan) {
    const leaks_file files[LEAKS_FILES] = {
        {"factory-scan", factory_leaks_scan, factory_leaks_scan_len},
        {"factory-said", factory_leaks_said, factory_leaks_said_len},
        {"leaks.toml", factory_leaks_rules, factory_leaks_rules_len}};
    char *path = leaks_path_room;
    if (port == NULL || port->sys == NULL) return leaks_refused;
    for (size_t index = 0; index < LEAKS_FILES; index++) {
        if (!leaks_path(scan, files[index].name, path) || !leaks_same(port, path, &files[index])) return leaks_refused;
    }
    return leaks_path(scan, files[0].name, path) && strcmp(path, scan) == 0 ? NULL : leaks_refused;
}
