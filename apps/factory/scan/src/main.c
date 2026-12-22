#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/scan/scan.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { SCAN_WORDS_MIN = 3, SCAN_KEY_FILE_WORD = 1, SCAN_FIRST_BLOB_WORD = 2, SCAN_KEY_FILE_MAX = 8192 };

static unsigned char scan_file[SCAN_BYTES_MAX + 1];
static scan_key scan_wanted;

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

int main(int argc, char **argv) {
    size_t len = 0;
    bool found = false;
    if (argc < SCAN_WORDS_MIN || !load(argv[SCAN_KEY_FILE_WORD], SCAN_KEY_FILE_MAX, &len)) return SCAN_UNCHECKED;
    if (!scan_key_take(scan_file, len, &scan_wanted)) return SCAN_UNCHECKED;
    for (int word = SCAN_FIRST_BLOB_WORD; word < argc; word++) {
        if (!load(argv[word], sizeof scan_file, &len)) return SCAN_UNCHECKED;
        found = scan_holds(&scan_wanted, scan_file, len) || found;
    }
    return found ? SCAN_FOUND : SCAN_CLEAN;
}
