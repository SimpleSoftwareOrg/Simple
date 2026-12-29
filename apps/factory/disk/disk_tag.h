#ifndef APPS_FACTORY_DISK_DISK_TAG_H
#define APPS_FACTORY_DISK_DISK_TAG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    DISK_TAG_SIG_LEN = 43
};

typedef struct disk_tag_frame_t {
    uint64_t bytes;
    uint64_t rebuild;
    bool tagged;
} disk_tag_frame_t;

__attribute__((warn_unused_result)) bool disk_tag_is_signature(const unsigned char *bytes, size_t len);
void disk_tag_init(disk_tag_frame_t *frame, uint64_t own_bytes);
void disk_tag_add(disk_tag_frame_t *frame, uint64_t entry_bytes);
void disk_tag_mark(disk_tag_frame_t *frame);
void disk_tag_fold(disk_tag_frame_t *parent, const disk_tag_frame_t *child);

#endif
