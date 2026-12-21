#include <stdbool.h>
#include <stdint.h>

#include "systems/inbox/mail/reply_rules/reply_rules.h"

uint8_t mail_reply_pick_closed_window(int64_t now_utc, int64_t record_close, int64_t channel_close,
                                      int64_t *out_closes_utc) {
    bool rec_hit = record_close > 0 && now_utc >= record_close;
    bool ch_hit = channel_close > 0 && now_utc >= channel_close;
    if (rec_hit && (!ch_hit || record_close <= channel_close)) {
        if (out_closes_utc != NULL) *out_closes_utc = record_close;
        return MAIL_REPLY_REJECT_RECORD_WINDOW_CLOSED;
    }
    if (ch_hit) {
        if (out_closes_utc != NULL) *out_closes_utc = channel_close;
        return MAIL_REPLY_REJECT_WINDOW_CLOSED;
    }
    if (out_closes_utc != NULL) *out_closes_utc = 0;
    return 0;
}

bool mail_reply_pick_effective_close(int64_t record_close, int64_t channel_close, int64_t *out_closes_utc) {
    int64_t closes = 0;
    if (record_close <= 0 && channel_close <= 0) return false;
    if (record_close > 0) closes = record_close;
    if (channel_close > 0 && (closes == 0 || channel_close < closes)) closes = channel_close;
    if (out_closes_utc != NULL) *out_closes_utc = closes;
    return true;
}

void mail_reply_bump_counter(uint32_t *counter) {
    if (*counter < UINT32_MAX) *counter += 1;
}
