#include <stdint.h>

#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/shared/posting_content/src/posting_content_glue.h"
#include "systems/posting/shared/posting_content/src/posting_content_internal.h"
#include "systems/posting/shared/posting_last_look/posting_last_look.h"
#include "systems/posting/shared/posting_zone/posting_zone.h"

enum { LEAVES_MICROS_PER_S = 1000000 };

void posting_content_book_on_limit(void *raw, const ev_head *head, const editorial_missed_limit_set *event) {
    posting_content_state *state = raw;
    (void)head;
    posting_last_look_limit(&state->last_look, event->limit_s);
}

void posting_content_book_on_quiet(void *raw, const ev_head *head, const editorial_rule_quiet_date *event) {
    posting_content_state *state = raw;
    (void)head;
    posting_last_look_date_quiet(&state->last_look, event->local_day, pc_take_order(state));
}

void posting_content_book_on_unquiet(void *raw, const ev_head *head, const editorial_rule_quiet_date *event) {
    posting_content_state *state = raw;
    (void)head;
    posting_last_look_date_open(&state->last_look, event->local_day);
}

void posting_content_book_on_cadence(void *raw, const ev_head *head, const editorial_rule_cadence_set *event) {
    posting_content_state *state = raw;
    (void)head;
    posting_last_look_weekdays(&state->last_look, event->channel, event->quiet_weekdays, pc_take_order(state));
}

void posting_content_book_on_switch(void *raw, const ev_head *head, const channels_switch_set *event) {
    posting_content_state *state = raw;
    (void)head;
    if (event->person == 0 || event->enabled > 1u) return;
    posting_last_look_switch(&state->last_look, event->channel, event->enabled != 0);
}

static int32_t local_day_of(const posting_content_state *state, int64_t utc) {
    const posting_zone_setting zone = pc_zone_setting(&state->zone);
    const int64_t last_utc = (int64_t)POSTING_ZONE_LAST_DAY * POSTING_ZONE_SECONDS_PER_DAY;
    int32_t local_day = -1;
    int64_t day;
    if (utc < 0 || utc > last_utc) return local_day;
    day = posting_zone_floor_div(utc + (state->has_zone == 0 ? 0 : posting_zone_offset_s(&zone, utc)), POSTING_ZONE_SECONDS_PER_DAY);
    if (day >= 0 && day <= POSTING_ZONE_LAST_DAY) local_day = day & INT32_MAX;
    return local_day;
}

static bool is_first_send(uint16_t operation) {
    return operation == CHANNELS_OP_SEND || operation == CHANNELS_OP_PUBLISH_STEP;
}

posting_stay posting_content_stays(const posting_content_state *state, const posting_content_call *call) {
    const uint32_t slot = state != NULL && is_first_send(call->operation) ? pc_find_pub(state, call->pub_id) : PC_NO_SLOT;
    const posting_content_pub *pub;
    posting_last_look_post post;
    int64_t now_utc;
    if (slot == PC_NO_SLOT) return POSTING_STAY_NOT;
    pub = &state->pubs[slot];
    if (posting_book_is_out(pub)) return POSTING_STAY_ONLINE;
    now_utc = posting_zone_floor_div(call->time_us, LEAVES_MICROS_PER_S);
    post = (posting_last_look_post){.order = pub->order, .due_utc = pub->due_utc, .due_day = local_day_of(state, pub->due_utc),
                                    .today = local_day_of(state, now_utc), .channel = pub->channel};
    return posting_last_look_why(&state->last_look, &post, now_utc);
}
