#ifndef LIB_RT_EVFOLLOW_EVFOLLOW_H
#define LIB_RT_EVFOLLOW_EVFOLLOW_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    EVFOLLOW_HEADER_BYTES = RAWFILE_HEADER_BYTES,
    EVFOLLOW_COMMIT_BYTES = RAWFILE_COMMIT_BYTES,
    EVFOLLOW_MIN_BUFFER_BYTES = RAWFILE_MIN_GROUP_BYTES + RAWFILE_COMMIT_BYTES,
    EVFOLLOW_ORIGIN_WINDOW_BYTES = RAWFILE_ORIGIN_WINDOW_BYTES,
    EVFOLLOW_MAX_NAME_BYTES = RAWFILE_MAX_NAME_BYTES
};

typedef enum {
    EVFOLLOW_OK = 0,
    EVFOLLOW_NONE,
    EVFOLLOW_STOPPED,
    EVFOLLOW_TAKEN_BACK,
    EVFOLLOW_ARG,
    EVFOLLOW_MISSING,
    EVFOLLOW_PLACE,
    EVFOLLOW_CORRUPT,
    EVFOLLOW_REFUSED,
    EVFOLLOW_CLOSED,
    EVFOLLOW_IO
} evfollow_rc;

typedef struct evfollow_place {
    uint64_t offset;
    uint64_t group;
    uint32_t crc;
} evfollow_place;

typedef bool (*evfollow_visit_fn)(void *context, const rawfile_record *record);

typedef struct evfollow_visit_ops {
    evfollow_visit_fn call;
} evfollow_visit_ops;

typedef struct evfollow_visit {
    const evfollow_visit_ops *ops;
    void *context;
} evfollow_visit;

typedef struct evfollow_args {
    ports_kfs_t files;
    core_str_t name;
    unsigned char *buffer;
    uint32_t buffer_bytes;
    const evfollow_place *from;
    uint64_t after;
} evfollow_args;

typedef struct evfollow {
    rawfile file;
    unsigned char *buffer;
    uint32_t buffer_bytes;
    evfollow_place place;
    uint64_t window_at;
    uint32_t window_bytes;
    bool open;
} evfollow;

__attribute__((warn_unused_result)) evfollow_place evfollow_start_place(void);
__attribute__((warn_unused_result)) evfollow_rc evfollow_open(evfollow *follower, const evfollow_args *args);
void evfollow_close(evfollow *follower);
__attribute__((warn_unused_result)) bool evfollow_is_open(const evfollow *follower);
__attribute__((warn_unused_result)) evfollow_place evfollow_at(const evfollow *follower);
__attribute__((warn_unused_result)) uint32_t evfollow_group_max(const evfollow *follower);
__attribute__((warn_unused_result)) evfollow_rc evfollow_read(evfollow *follower, const evfollow_place *stop, evfollow_visit visit, uint64_t *groups_read);
__attribute__((warn_unused_result)) evfollow_rc evfollow_resolve(const evfollow *follower, rawfile_record *record, unsigned char *window,
                                                                 uint32_t window_cap);

#endif
