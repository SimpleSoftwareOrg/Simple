#include "systems/posting/editorial/editorial_follow/editorial_follow.h"

static bool follow_zero(const uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static bool follow_ids_named(const editorial_pub_follow_op *event) {
    if (follow_zero(event->pub_id, sizeof event->pub_id) || follow_zero(event->old_pub_id, sizeof event->old_pub_id)) return false;
    return !follow_zero(event->post_id, sizeof event->post_id);
}

static bool follow_meta_valid(const editorial_pub_follow_op *event) {
    if (event->revision == 0 || event->channel < 1 || event->channel > EDITORIAL_FOLLOW_CHANNELS_MAX) return false;
    if (event->operation != EDITORIAL_FOLLOW_OP_EDIT && event->operation != EDITORIAL_FOLLOW_OP_DELETE) return false;
    return follow_ids_named(event) && follow_zero(event->reserved, sizeof event->reserved);
}

bool editorial_pub_follow_op_valid(const editorial_pub_follow_op *event, uint32_t record_bytes, const void *tail,
                                   uint32_t tail_bytes) {
    if (event->remote_id_bytes > EDITORIAL_PUB_FOLLOW_REMOTE_MAX || tail_bytes != event->remote_id_bytes) return false;
    if (record_bytes != sizeof *event + tail_bytes || (tail_bytes > 0 && tail == NULL)) return false;
    return follow_meta_valid(event);
}
