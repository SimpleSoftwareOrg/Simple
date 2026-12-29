#ifndef LIB_DRV_TREEPUT_TREEPUT_H
#define LIB_DRV_TREEPUT_TREEPUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/treerows/treerows.h"

enum { TREEPUT_LINK_ROOM = 4096, TREEPUT_LISTING_BYTES = 32768, TREEPUT_LISTINGS = 2, TREEPUT_NOTE_BYTES = 128 };

typedef struct treeput_place {
    int32_t above;
    const char *name;
} treeput_place;

typedef struct treeput_sys {
    int (*open)(void *context, const treeput_place *folder);
    void (*close)(void *context, int folder);
    int (*make)(void *context, const treeput_place *folder);
    int (*write)(void *context, const treeput_place *file, core_str_t bytes, bool executable);
    int (*link)(void *context, const treeput_place *link, const char *target);
    int (*move)(void *context, const treeput_place *from, const treeput_place *target);
    int (*remove)(void *context, const treeput_place *place, bool folder);
    int (*allow)(void *context, const treeput_place *folder);
    int64_t (*read)(void *context, const treeput_place *file, char *bytes, size_t capacity);
    int64_t (*list)(void *context, int folder, char *names, size_t capacity);
} treeput_sys;

extern const treeput_sys treeput_sys_libc;

typedef struct treeput_source {
    void *context;
    bool (*bytes)(void *context, const treerows_row *row, core_str_t *bytes);
    bool (*repository)(void *context, const treeput_place *place, const treerows_entry *entry);
} treeput_source;

typedef enum treeput_rc { TREEPUT_OK = 0, TREEPUT_ARGUMENT, TREEPUT_NOT_GIVEN, TREEPUT_NO_ROOM, TREEPUT_FAILED } treeput_rc;

typedef struct treeput_config {
    const treeput_sys *sys;
    void *sys_context;
    treeput_source source;
    uint64_t machine_start;
    int32_t folder;
} treeput_config;

typedef struct treeput_report {
    uint32_t written;
    uint32_t removed;
    bool anew;
} treeput_report;

typedef struct treeput_walk {
    treerows_view held;
    treerows_view wanted;
    treerows_cursor held_cursor;
    treerows_cursor wanted_cursor;
    treerows_entry before;
    treerows_entry after;
    int32_t order;
} treeput_walk;

typedef struct treeput {
    treeput_config config;
    treeput_report report;
    treeput_walk walk;
    uint64_t lifted;
    int32_t tree;
    int32_t above;
    size_t above_length;
    char above_path[TREEROWS_PATH_ROOM];
    char path[TREEROWS_PATH_ROOM];
    char target[TREEPUT_LINK_ROOM];
    char names[TREEPUT_LISTINGS][TREEPUT_LISTING_BYTES];
} treeput;

__attribute__((warn_unused_result)) bool treeput_init(treeput *folder, const treeput_config *config);
__attribute__((warn_unused_result)) treeput_rc treeput_to(treeput *folder, const treerows_view *held, const treerows_view *wanted);

#endif
