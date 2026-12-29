#ifndef APPS_FACTORY_SCAN_SCAN_H
#define APPS_FACTORY_SCAN_SCAN_H

#include <stdbool.h>
#include <stddef.h>

enum { SCAN_KEY_MIN = 8, SCAN_KEY_MAX = 4096, SCAN_STRETCH = 16, SCAN_BYTES_MAX = 1048576 };

enum { SCAN_CLEAN = 0, SCAN_FOUND = 1, SCAN_UNCHECKED = 2 };

typedef struct scan_key {
    size_t len;
    unsigned char bytes[SCAN_KEY_MAX];
} scan_key;

__attribute__((warn_unused_result)) bool scan_key_take(const unsigned char *file, size_t len, scan_key *key);
__attribute__((warn_unused_result)) bool scan_holds(const scan_key *key, const unsigned char *bytes, size_t len);

#endif
