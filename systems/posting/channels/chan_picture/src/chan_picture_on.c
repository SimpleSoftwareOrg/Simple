#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/base/core/units.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "systems/posting/channels/chan_picture/src/chan_picture_internal.h"
#include "systems/posting/shared/posting_pictures/posting_pictures.h"

static const int64_t picture_out_us = (int64_t)CHAN_SYNC_PICTURE_WAIT_S * CORE_MICROS_PER_SECOND;

static core_str_t picture_of_post(const posting_content_view *post, uint8_t wanted, uint8_t *count) {
    core_str_t found = {NULL, 0};
    uint8_t seen = 0;
    for (uint8_t index = 0; index < post->image_count && index < POSTING_CONTENT_IMAGES_MAX; index++) {
        const posting_content_image *image = &post->images[index];
        if (image->has_url == 0 || image->url_len > sizeof image->url) continue;
        if (seen == wanted) found = (core_str_t){image->url, image->url_len};
        seen += 1;
    }
    *count = seen;
    return found;
}

chan_picture_scratch *chan_picture_room(ev_out *out) {
    uint32_t bytes = 0;
    chan_picture_scratch *room = ev_scratch(out, &bytes);
    return bytes < sizeof *room ? NULL : room;
}

core_str_t chan_picture_address(chan_picture_scratch *room, const posting_content_state *content, const chan_picture_row *row,
                                uint8_t *count) {
    core_str_t none = {NULL, 0};
    core_str_t found;
    *count = 0;
    if (!posting_content_lookup(content, row->ask.pub_id, &room->view)) return none;
    found = picture_of_post(&room->view, row->index, count);
    if (!posting_pictures_under_base(posting_content_image_base(content), found)) return none;
    return posting_picture_ask_place(found, 0, &room->place) ? found : none;
}

void chan_picture_on_wanted(const ev_view *view, const ev_head *head, const channels_picture_wanted *event, ev_out *out) {
    const chan_picture_state *state = chan_picture_read_state(view);
    (void)head;
    (void)event;
    if (state == NULL) return;
    clockwake_after_step(out, CHANNELS_CLOCK_WAKE, (clockwake_need){.seconds = 1}, state->wake_s);
}

static bool picture_is_out(const chan_picture_state *state, int64_t now_us) {
    for (uint32_t index = 0; index < CHANNELS_CHANNELS_MAX; index++) {
        const chan_picture_row *row = &state->rows[index];
        if (row->call != 0 && now_us - row->ask.asked_us < picture_out_us) return true;
    }
    return false;
}

static uint32_t picture_oldest_waiting(const chan_picture_state *state) {
    uint32_t best = CHANNELS_CHANNELS_MAX;
    for (uint32_t index = 0; index < CHANNELS_CHANNELS_MAX; index++) {
        if (state->rows[index].is_waiting == 0) continue;
        if (best == CHANNELS_CHANNELS_MAX || state->rows[index].ask.asked_us < state->rows[best].ask.asked_us) best = index;
    }
    return best;
}

static void picture_want(const chan_picture_state *state, const chan_picture_arg *arg, ev_out *out) {
    outcall_want want = {.service = CHANNELS_SERVICE_PICTURE, .operation = CHANNELS_OP_PICTURE,
                         .budget_ms = CHAN_PICTURE_BUDGET_MS, .attempts_max = 1};
    want.call = state->next_call < UINT32_MAX ? state->next_call + 1u : 1u;
    memcpy(want.arg, arg, sizeof want.arg);
    chan_picture_emit_want(out, &want);
}

static void picture_start(const ev_view *view, const chan_picture_state *state, uint32_t slot, ev_out *out) {
    const chan_picture_row *row = &state->rows[slot];
    chan_picture_scratch *room = chan_picture_room(out);
    chan_picture_arg arg = {.index = row->index};
    channels_picture_said said = {.said = CHANNELS_PICTURE_SILENT};
    core_str_t address;
    if (room == NULL) return;
    arg.channel = core_at_most_u8(slot + 1u, CHANNELS_CHANNELS_MAX);
    address = chan_picture_address(room, chan_picture_read_content(view), row, &arg.count);
    if (row->index != 0) arg.count = row->count;
    memcpy(arg.pub_id, row->ask.pub_id, CHANNELS_ID_BYTES);
    if (address.len != 0) {
        picture_want(state, &arg, out);
        return;
    }
    memcpy(said.pub_id, row->ask.pub_id, CHANNELS_ID_BYTES);
    said.channel = arg.channel;
    chan_picture_emit_said(out, &said);
}

void chan_picture_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const chan_picture_state *state = chan_picture_read_state(view);
    clockwake_need need = {.seconds = 0};
    uint32_t slot;
    if (state == NULL || picture_is_out(state, head->time_us)) return;
    slot = picture_oldest_waiting(state);
    if (slot == CHANNELS_CHANNELS_MAX) return;
    picture_start(view, state, slot, out);
    if (chan_picture_has_waiting(state, slot)) need.seconds = 1;
    clockwake_after_tick(out, CHANNELS_CLOCK_WAKE, need, event);
}

static uint8_t picture_said_of(const outcall_done *done) {
    uint8_t said = done->done_arg[0];
    return said >= CHANNELS_PICTURE_SAME && said <= CHANNELS_PICTURE_SILENT ? said : CHANNELS_PICTURE_SILENT;
}

void chan_picture_on_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    const chan_picture_state *state = chan_picture_read_state(view);
    channels_picture_said said = {.said = picture_said_of(event)};
    const chan_picture_row *row;
    uint32_t slot;
    bool has_next;
    (void)head;
    if (event->service != CHANNELS_SERVICE_PICTURE || state == NULL) return;
    slot = chan_picture_find_call(state, event->call);
    if (slot == CHANNELS_CHANNELS_MAX) return;
    row = &state->rows[slot];
    has_next = said.said == CHANNELS_PICTURE_SAME && row->index + 1 < row->count;
    if (!has_next) {
        memcpy(said.pub_id, row->ask.pub_id, CHANNELS_ID_BYTES);
        said.channel = core_at_most_u8(slot + 1u, CHANNELS_CHANNELS_MAX);
        chan_picture_emit_said(out, &said);
    }
    if (!has_next && !chan_picture_has_waiting(state, slot)) return;
    clockwake_after_step(out, CHANNELS_CLOCK_WAKE, (clockwake_need){.seconds = 1}, state->wake_s);
}
