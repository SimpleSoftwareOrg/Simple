#ifndef APPS_FACTORY_DISK_DISK_OPEN_H
#define APPS_FACTORY_DISK_DISK_OPEN_H

#include <stdbool.h>
#include <stdint.h>
#include <sys/stat.h>

typedef enum disk_open_t {
    DISK_OPEN_DONE = 0,
    DISK_OPEN_GONE = 1,
    DISK_OPEN_CLOSED = 2,
    DISK_OPEN_REPLACED = 3
} disk_open_t;

typedef struct disk_child_t {
    struct stat facts;
    int32_t descriptor;
} disk_child_t;

__attribute__((warn_unused_result)) disk_open_t disk_open_child(int32_t parent_fd, const char *name, const struct stat *seen, disk_child_t *child);
__attribute__((warn_unused_result)) bool disk_open_is_gap(disk_open_t outcome);

#endif
