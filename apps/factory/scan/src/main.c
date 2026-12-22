#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/scan/scan_report.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { SCAN_WORDS = 4, SCAN_KEY_WORD = 1, SCAN_PATCH_WORD = 2, SCAN_REPORT_WORD = 3, SCAN_KEY_FILE_MAX = 8192 };

static unsigned char scan_file[SCAN_BYTES_MAX + 1];
static scan_key scan_wanted;
static scan_room scan_decoded;

static bool read_all(int descriptor, unsigned char *into, size_t cap, size_t *len) {
    size_t used = 0;
    while (used < cap) {
        ssize_t got = read(descriptor, into + used, cap - used);
        if (got < 0) return false;
        if (got == 0) break;
        used += (size_t)got;
    }
    *len = used;
    return used < cap;
}

static bool load(const char *path, size_t cap, size_t *len) {
    struct stat facts;
    int64_t opened = posix_fs_open_file(path);
    int descriptor;
    bool loaded;
    if (opened < 0 || opened > INT_MAX) return false;
    descriptor = opened & INT_MAX;
    loaded = fstat(descriptor, &facts) == 0 && S_ISREG(facts.st_mode) && read_all(descriptor, scan_file, cap, len);
    (void)close(descriptor);
    return loaded;
}

static uint8_t scan_patch(size_t len) {
    return scan_holds(&scan_wanted, scan_file, len) ? SCAN_FOUND : SCAN_CLEAN;
}

static uint8_t scan_one(const char *path, bool report) {
    size_t len = 0;
    if (!load(path, sizeof scan_file, &len)) return SCAN_UNCHECKED;
    return report ? scan_report(&scan_wanted, &scan_decoded, scan_file, len) : scan_patch(len);
}

static uint8_t scan_single(const char *path) {
    size_t len = 0;
    if (!load(path, sizeof scan_file, &len)) return SCAN_UNCHECKED;
    if (scan_is_patch(scan_file, len)) return scan_patch(len);
    return scan_report(&scan_wanted, &scan_decoded, scan_file, len);
}

static uint8_t scan_pair(const char *patch, const char *report) {
    uint8_t first = scan_one(patch, false);
    uint8_t second = scan_one(report, true);
    if (first == SCAN_FOUND || second == SCAN_FOUND) return SCAN_FOUND;
    return first == SCAN_CLEAN ? second : first;
}

int main(int argc, char **argv) {
    size_t len = 0;
    const char *patch;
    const char *report;
    if (argc != SCAN_WORDS || !load(argv[SCAN_KEY_WORD], SCAN_KEY_FILE_MAX, &len)) return SCAN_UNCHECKED;
    if (!scan_key_take(scan_file, len, &scan_wanted)) return SCAN_UNCHECKED;
    patch = argv[SCAN_PATCH_WORD];
    report = argv[SCAN_REPORT_WORD];
    return strcmp(patch, report) == 0 ? scan_single(patch) : scan_pair(patch, report);
}
