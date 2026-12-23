#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFTING_SRC_DRAFTING_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFTING_SRC_DRAFTING_INTERNAL_H

#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/approval_watch/approval_watch.h"
#include "systems/posting/editorial/draft_text/draft_event_checks.h"
#include "systems/posting/editorial/draft_text/draft_text.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

static const uint8_t DRAFTING_ATTENTION_BITS[6] = {0u, 1u, 2u, 4u, 8u, 16u};

typedef struct drafting_slot {
    size_t index;
    bool found;
} drafting_slot;

typedef struct drafting_emit_ctx {
    const drafting_state *state;
    drafting_scratch *room;
    ev_out *out;
    int64_t now_utc;
    uint64_t seq;
    uint32_t drafts;
    uint32_t edits;
    uint32_t stales;
    uint32_t withdraws;
    uint32_t attentions;
    uint64_t fact_seq;
    bool late;
    bool need_wake;
    const posting_content_state *content;
    const posting_zone_setting *zone;
    posting_route_change change;
    bool by_setting;
} drafting_emit_ctx;

typedef struct drafting_content_parts {
    const char *djs;
    const char *description_en;
    const char *description_bg;
    const char *short_description_en;
    const char *short_description_bg;
    const char *dress_code;
    const char *dress_code_bg;
} drafting_content_parts;

void drafting_bump_unapplied(drafting_state *state);
bool drafting_needs_stale(uint8_t state);
void drafting_ask_stale(drafting_emit_ctx *ctx, const drafting_post *post, uint8_t reason);
void drafting_notify_live(drafting_emit_ctx *ctx, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t reason);
void drafting_check_approvals(drafting_emit_ctx *ctx);
bool drafting_split_content(const calendar_event_content_set *event, ev_bytes tail, drafting_content_parts *parts);
bool drafting_valid_core(const calendar_event_set *event);
bool drafting_valid_short_text(const calendar_put_name *event, ev_bytes tail);
bool drafting_valid_content(const calendar_event_content_set *event, ev_bytes tail, drafting_content_parts *parts);
bool drafting_valid_tickets(const calendar_event_tickets_set *event, ev_bytes tail);
bool drafting_valid_images(const calendar_event_images_set *event, ev_bytes tail);

drafting_slot drafting_find_event_slot(const drafting_state *state, const uint8_t event_id[CALENDAR_ID_BYTES]);
drafting_slot drafting_find_slot_to_free(const drafting_state *state, const posting_event_fact *fact);
void drafting_record_now(drafting_state *state, const ev_head *head);
posting_event_fact drafting_stamp_fact(const ev_head *head, posting_event_fact fact);
drafting_event *drafting_take_fact(drafting_state *data, const ev_head *head, posting_event_fact fact, bool valid);
drafting_slot drafting_find_post_slot(const drafting_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
drafting_slot drafting_find_pub_slot(const drafting_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
bool drafting_post_has_live(const drafting_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision);

bool drafting_apply_core(drafting_event *target, const calendar_event_set *event);
bool drafting_apply_name(drafting_event *target, const calendar_put_name *event, ev_bytes tail);
bool drafting_apply_slug(drafting_event *target, const calendar_put_name *event, ev_bytes tail);
bool drafting_apply_content(drafting_event *target, const calendar_event_content_set *event, ev_bytes tail);
bool drafting_apply_tickets(drafting_event *target, const calendar_event_tickets_set *event, ev_bytes tail);
bool drafting_apply_images(drafting_event *target, const calendar_event_images_set *event, ev_bytes tail);

bool drafting_route_matches_with(const drafting_state *state, const drafting_route *route,
                                 const drafting_event *event, const drafting_channel *override_channel);
bool drafting_in_window(int64_t now_utc, int64_t start_utc, uint16_t window_days);
bool drafting_waiting_window(int64_t now_utc, int64_t start_utc, uint16_t window_days);
size_t drafting_ordered_events(const drafting_state *state, drafting_event_order out[DRAFTING_EVENTS_CAP]);
bool drafting_post_matches_any_route(const drafting_state *state, const drafting_post *post,
                                     const drafting_route *override_route, const drafting_channel *override_channel);
bool drafting_event_has_undrafted_route(const drafting_state *state, const drafting_event *event);
bool drafting_any_route_on(const drafting_state *state);
uint32_t drafting_next_window_wait(const drafting_state *state, int64_t now_utc);

void drafting_state_on_cal_set(void *state, const ev_head *head, const calendar_event_set *event);
void drafting_state_on_cal_name(void *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail);
void drafting_state_on_cal_slug(void *state, const ev_head *head, const calendar_put_name *event, ev_bytes tail);
void drafting_state_on_cal_drop(void *state, const ev_head *head, const calendar_drop_event *event);
void drafting_state_on_cal_body(void *state, const ev_head *head, const calendar_event_content_set *event, ev_bytes tail);
void drafting_state_on_cal_tix(void *state, const ev_head *head, const calendar_event_tickets_set *event, ev_bytes tail);
void drafting_state_on_cal_img(void *state, const ev_head *head, const calendar_event_images_set *event, ev_bytes tail);
void drafting_state_on_route(void *state, const ev_head *head, const editorial_route_set *event);
void drafting_state_on_channel(void *state, const ev_head *head, const editorial_channel_set *event, ev_bytes tail);
void drafting_state_on_window(void *state, const ev_head *head, const editorial_planning_window_set *event);
void drafting_state_on_post_draft(void *state, const ev_head *head, const editorial_post_drafted *event, ev_bytes tail);
void drafting_state_on_post_stale(void *state, const ev_head *head, const editorial_post_stale *event);
void drafting_state_on_post_appr(void *state, const ev_head *head, const editorial_post_approved *event);
void drafting_state_on_post_sched(void *state, const ev_head *head, const editorial_post_scheduled *event);
void drafting_state_on_post_rej(void *state, const ev_head *head, const editorial_post_rejected *event, ev_bytes tail);
void drafting_state_on_post_wdr(void *state, const ev_head *head, const editorial_post_withdrawn *event, ev_bytes tail);
void drafting_state_on_pub_due(void *state, const ev_head *head, const editorial_pub_due *event);
void drafting_state_on_pub_live(void *state, const ev_head *head, const editorial_pub_live *event, ev_bytes tail);
void drafting_state_on_pub_attn(void *state, const ev_head *head, const editorial_pub_attention *event);
void drafting_state_on_tick(void *state, const ev_head *head, const clock_tick *event);
void drafting_state_on_wake(void *state, const ev_head *head, const clock_wake *event);

void drafting_on_cal_set(const ev_view *view, const ev_head *head, const calendar_event_set *event, ev_out *out);
void drafting_on_cal_name(const ev_view *view, const ev_head *head, const calendar_put_name *event, ev_out *out);
void drafting_on_cal_slug(const ev_view *view, const ev_head *head, const calendar_put_name *event, ev_out *out);
void drafting_on_cal_drop(const ev_view *view, const ev_head *head, const calendar_drop_event *event, ev_out *out);
void drafting_on_cal_body(const ev_view *view, const ev_head *head, const calendar_event_content_set *event, ev_out *out);
void drafting_on_cal_tix(const ev_view *view, const ev_head *head, const calendar_event_tickets_set *event, ev_out *out);
void drafting_on_cal_img(const ev_view *view, const ev_head *head, const calendar_event_images_set *event, ev_out *out);
void drafting_on_route(const ev_view *view, const ev_head *head, const editorial_route_set *event, ev_out *out);
void drafting_on_channel(const ev_view *view, const ev_head *head, const editorial_channel_set *event, ev_out *out);
void drafting_on_window(const ev_view *view, const ev_head *head, const editorial_planning_window_set *event, ev_out *out);
void drafting_on_form(const ev_view *view, const ev_head *head, const editorial_route_form_set *event, ev_out *out);
void drafting_on_zone(const ev_view *view, const ev_head *head, const editorial_rule_zone_set *event, ev_out *out);
void drafting_on_ids(const ev_view *view, const ev_head *head, const editorial_route_ids_set *event, ev_out *out);
void drafting_on_story(const ev_view *view, const ev_head *head, const editorial_route_story_set *event, ev_out *out);
void drafting_on_base(const ev_view *view, const ev_head *head, const editorial_image_base_set *event, ev_out *out);
void drafting_on_prefix(const ev_view *view, const ev_head *head, const editorial_image_form_set *event, ev_out *out);
void drafting_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);

const drafting_state *drafting_read_state(const ev_view *view);
const posting_content_state *drafting_read_content(const ev_view *view);
unsigned char *drafting_emit_draft(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes);
unsigned char *drafting_emit_edit(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes);
bool drafting_emit_stale(ev_out *out, const editorial_stale_wanted *event);
unsigned char *drafting_emit_withdraw(ev_out *out, const editorial_note_wanted *event, uint32_t tail_bytes);
bool drafting_emit_attn(ev_out *out, const editorial_pub_attention *event);

#endif
