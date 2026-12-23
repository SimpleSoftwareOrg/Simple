#include "apps/factory/disk/disk_tag.h"

#include <string.h>

static const unsigned char disk_tag_sig[] = "Signature: 8a477f597d28d172789f06886806bc55";

static uint64_t disk_tag_add_sat(uint64_t left, uint64_t right) {
    return right > UINT64_MAX - left ? UINT64_MAX : left + right;
}

bool disk_tag_is_signature(const unsigned char *bytes, size_t len) {
    if (bytes == NULL || len < DISK_TAG_SIG_LEN) {
        return false;
    }
    return memcmp(bytes, disk_tag_sig, DISK_TAG_SIG_LEN) == 0;
}

void disk_tag_init(disk_tag_frame_t *frame, uint64_t own_bytes) {
    if (frame == NULL) {
        return;
    }
    frame->bytes = own_bytes;
    frame->rebuild = 0u;
    frame->tagged = false;
}

void disk_tag_add(disk_tag_frame_t *frame, uint64_t entry_bytes) {
    if (frame == NULL) {
        return;
    }
    frame->bytes = disk_tag_add_sat(frame->bytes, entry_bytes);
    if (frame->tagged) {
        frame->rebuild = frame->bytes;
    }
}

void disk_tag_mark(disk_tag_frame_t *frame) {
    if (frame == NULL) {
        return;
    }
    frame->tagged = true;
    frame->rebuild = frame->bytes;
}

void disk_tag_fold(disk_tag_frame_t *parent, const disk_tag_frame_t *child) {
    if (parent == NULL || child == NULL) {
        return;
    }
    uint64_t child_rebuild = child->rebuild > child->bytes ? child->bytes : child->rebuild;
    parent->bytes = disk_tag_add_sat(parent->bytes, child->bytes);
    if (parent->tagged) {
        parent->rebuild = parent->bytes;
    } else {
        parent->rebuild = disk_tag_add_sat(parent->rebuild, child_rebuild);
    }
}
