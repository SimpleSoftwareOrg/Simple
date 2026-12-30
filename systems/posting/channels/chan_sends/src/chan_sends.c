#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/channels/chan_sends/src/chan_sends_internal.h"

static bool is_row_of(const chan_sends_row *row, const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    return row->order != 0 && memcmp(row->pub_id, pub_id, CHANNELS_ID_BYTES) == 0;
}

static chan_sends_row *row_for(chan_sends_state *state, const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    chan_sends_row *oldest = &state->rows[0];
    for (uint32_t index = 0; index < CHAN_SENDS_CAP; index++) {
        chan_sends_row *row = &state->rows[index];
        if (is_row_of(row, pub_id)) return row;
        if (row->order < oldest->order) oldest = row;
    }
    return oldest;
}

void chan_sends_starts_on_started(void *raw, const ev_head *head, const channels_started *event) {
    chan_sends_state *state = raw;
    chan_sends_row *row;
    int64_t start_utc;
    if (event->operation != CHANNELS_OP_SEND && event->operation != CHANNELS_OP_PUBLISH_STEP) return;
    row = row_for(state, event->pub_id);
    start_utc = ev_time_known(head) ? head->time_us / CORE_MICROS_PER_SECOND : 0;
    if (is_row_of(row, event->pub_id) && row->start_utc > 0 && row->start_utc < start_utc) start_utc = row->start_utc;
    memcpy(row->pub_id, event->pub_id, CHANNELS_ID_BYTES);
    row->start_utc = start_utc;
    state->last_order += 1;
    row->order = state->last_order;
}

int64_t chan_sends_from(const chan_sends_state *state, const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    if (state == NULL || pub_id == NULL) return 0;
    for (uint32_t index = 0; index < CHAN_SENDS_CAP; index++) {
        const chan_sends_row *row = &state->rows[index];
        if (!is_row_of(row, pub_id)) continue;
        return row->start_utc > CHAN_SENDS_CLOCK_S ? row->start_utc - CHAN_SENDS_CLOCK_S : 0;
    }
    return 0;
}
