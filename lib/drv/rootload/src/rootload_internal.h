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

enum { ROOTLOAD_OTHERS_WRITE = S_IWGRP | S_IWOTH };

typedef struct rootload_way {
    uint32_t user;
    uint32_t owner;
    size_t judged;
} rootload_way;

typedef struct rootload_told {
    const char *what;
    const char *why;
} rootload_told;

__attribute__((warn_unused_result)) bool rootload_is_held(const struct stat *found, const rootload_reader *reader);
__attribute__((warn_unused_result)) bool rootload_held(int32_t file, bool own_allowed);
__attribute__((warn_unused_result)) bool rootload_way_takes(rootload_way *way, const struct stat *found, bool last);
__attribute__((warn_unused_result)) int32_t rootload_walk(int32_t start, core_str_t path, rootload_way *way);
__attribute__((warn_unused_result)) uint32_t rootload_user(void);
__attribute__((warn_unused_result)) bool rootload_text(int32_t file, char *text, size_t *length);
void rootload_shut(int32_t file);
__attribute__((warn_unused_result)) bool rootload_say(rootload *load, rootload_told told);
__attribute__((warn_unused_result)) rootapp_host rootload_given(const rootload *load, const rootload_host *host);

#endif
