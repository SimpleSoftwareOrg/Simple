#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "apps/factory/scan/scan.h"

enum { SCAN_FIRST_BYTE = 0x21, SCAN_LAST_BYTE = 0x7e };

static const char scan_prefix[] = "OPENCODE_API_KEY=";

static bool printable(const unsigned char *bytes, size_t len) {
    for (size_t index = 0; index < len; index++) {
        if (bytes[index] < SCAN_FIRST_BYTE || bytes[index] > SCAN_LAST_BYTE) return false;
    }
    return true;
}

bool scan_key_take(const unsigned char *file, size_t len, scan_key *key) {
    size_t skip = sizeof scan_prefix - 1u;
    if (key == NULL) return false;
    memset(key, 0, sizeof *key);
    if (file == NULL) return false;
    if (len > 0u && file[len - 1u] == '\n') len--;
    if (len < skip || memcmp(file, scan_prefix, skip) != 0) skip = 0u;
    if (len - skip < SCAN_KEY_MIN || len - skip > SCAN_KEY_MAX) return false;
    if (!printable(file + skip, len - skip)) return false;
    memcpy(key->bytes, file + skip, len - skip);
    key->len = len - skip;
    return true;
}
