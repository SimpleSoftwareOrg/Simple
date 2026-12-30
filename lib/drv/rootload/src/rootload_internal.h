#ifndef LIB_DRV_ROOTLOAD_SRC_ROOTLOAD_INTERNAL_H
#define LIB_DRV_ROOTLOAD_SRC_ROOTLOAD_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/stat.h>

#include "lib/drv/rootload/rootload.h"

typedef struct rootload_reader {
    uint32_t user;
    bool own_allowed;
} rootload_reader;

typedef struct rootload_told {
    const char *what;
    const char *why;
} rootload_told;

__attribute__((warn_unused_result)) bool rootload_is_held(const struct stat *found, const rootload_reader *reader);
__attribute__((warn_unused_result)) int32_t rootload_folder(const char *path);
__attribute__((warn_unused_result)) bool rootload_held(int32_t file, bool own_allowed);
__attribute__((warn_unused_result)) bool rootload_text(int32_t file, char *text, size_t *length);
void rootload_shut(int32_t file);
__attribute__((warn_unused_result)) bool rootload_say(rootload *load, rootload_told told);

#endif
