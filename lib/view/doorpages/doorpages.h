#ifndef LIB_VIEW_DOORPAGES_DOORPAGES_H
#define LIB_VIEW_DOORPAGES_DOORPAGES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { DOORPAGES_FILES = 7 };

typedef struct doorpages_file {
    const char *address;
    const char *type;
    const unsigned char *bytes;
    size_t len;
    bool number_behind;
} doorpages_file;

extern const char doorpages_headers[];

__attribute__((warn_unused_result)) bool doorpages_at(uint32_t index, doorpages_file *file);

#endif
