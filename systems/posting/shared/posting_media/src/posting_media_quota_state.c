#include <string.h>

#include "systems/posting/shared/posting_media/posting_media.h"

bool posting_media_quota_needs_read(const posting_media_quota_state *quota, int64_t now_utc) {
    if (quota->set == 0) return true;
    if (now_utc < quota->read_utc) return true;
    if (now_utc - quota->read_utc >= POSTING_MEDIA_QUOTA_READ_S) return true;
    return quota->used >= quota->total;
}

uint32_t posting_media_quota_hold(const posting_media_quota_state *quota, int64_t now_utc) {
    posting_media_window window = {.live_utc = quota->live_utc, .head = quota->live_head, .count = quota->live_count};
    return posting_media_quota_wait(quota->used, quota->total, now_utc, &window);
}

uint32_t posting_media_quota_set_reading(posting_media_quota_state *quota, int64_t now_utc,
                                         const posting_media_quota_reading *reading) {
    quota->set = 1;
    quota->used = reading->used;
    quota->total = reading->total;
    quota->read_utc = now_utc;
    quota->call = 0;
    if (reading->used >= reading->total) return posting_media_quota_hold(quota, now_utc);
    return 0;
}

void posting_media_quota_clear(posting_media_quota_state *quota) {
    quota->call = 0;
    quota->set = 0;
}

void posting_media_quota_record_live(posting_media_quota_state *quota, int64_t now_utc, bool count_used) {
    uint8_t slot = 0;
    uint32_t wide;
    if (!count_used) return;
    if (quota->live_count < POSTING_MEDIA_WINDOW_CAP) {
        wide = ((uint32_t)quota->live_head + quota->live_count) % POSTING_MEDIA_WINDOW_CAP;
        memcpy(&slot, &wide, sizeof slot);
        quota->live_count++;
    } else {
        slot = quota->live_head;
        wide = ((uint32_t)quota->live_head + 1u) % POSTING_MEDIA_WINDOW_CAP;
        memcpy(&quota->live_head, &wide, sizeof quota->live_head);
    }
    quota->live_utc[slot] = now_utc;
    if (quota->set != 0 && quota->used < UINT32_MAX) quota->used++;
}
