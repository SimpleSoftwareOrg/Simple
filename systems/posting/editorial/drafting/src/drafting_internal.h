#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFTING_SRC_DRAFTING_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFTING_SRC_DRAFTING_INTERNAL_H

#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/approval_watch/approval_watch.h"
#include "systems/posting/editorial/draft_text/draft_event_checks.h"
#include "systems/posting/editorial/draft_text/draft_text.h"
#include "systems/posting/editorial/drafting_book/drafting_book_fold.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

static const uint8_t DRAFTING_ATTENTION_BITS[6] = {0u, 1u, 2u, 4u, 8u, 16u};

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
    const rules_state *rules;
    const posts_state *posts;
    const posting_zone_setting *zone;
    posting_route_change change;
    bool by_setting;
    bool in_tick;
    bool only_pictures;
    bool asks_anew;
} drafting_emit_ctx;

__attribute__((warn_unused_result)) bool drafting_needs_stale(uint8_t state);
__attribute__((warn_unused_result)) bool drafting_is_refreshable(uint8_t state);
__attribute__((warn_unused_result)) bool drafting_tick_leaves(const drafting_state *state, const posting_content_state *content, const drafting_route *route,
                                                              const drafting_post *post);
void drafting_ask_stale(drafting_emit_ctx *ctx, const drafting_post *post, uint8_t reason);
void drafting_notify_live(drafting_emit_ctx *ctx, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t reason);
void drafting_check_approvals(drafting_emit_ctx *ctx);
void drafting_look_after_setup(const ev_view *view, const ev_head *head, ev_out *out);

void drafting_mark_off(drafting_state *data);
void drafting_state_on_zone(void *state, const ev_head *head, const editorial_rule_zone_set *event);
void drafting_ask_marked(drafting_emit_ctx *ctx);
void drafting_ask_attention(drafting_emit_ctx *ctx, const drafting_pub *pub, uint8_t reason);
__attribute__((warn_unused_result)) bool drafting_may_be_online(const drafting_emit_ctx *ctx, const drafting_post *post);
void drafting_tell_overtaken(drafting_emit_ctx *ctx);
void drafting_mark_overtaken(drafting_state *data, const editorial_post_stale *event);
__attribute__((warn_unused_result)) bool drafting_was_overtaken(const drafting_emit_ctx *ctx, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void drafting_note_change(drafting_state *data, const drafting_event *event, posting_event_fact_kind kind, uint64_t before);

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
void drafting_state_on_pub_closed(void *state, const ev_head *head, const editorial_pub_follow_closed *event);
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
void drafting_on_pub_live(const ev_view *view, const ev_head *head, const editorial_pub_live *event, ev_out *out);
void drafting_on_ids(const ev_view *view, const ev_head *head, const editorial_route_ids_set *event, ev_out *out);
void drafting_on_account(const ev_view *view, const ev_head *head, const editorial_channel_account *event, ev_out *out);
void drafting_on_desc(const ev_view *view, const ev_head *head, const editorial_channel_desc *event, ev_out *out);
void drafting_on_story(const ev_view *view, const ev_head *head, const editorial_route_story_set *event, ev_out *out);
void drafting_on_base(const ev_view *view, const ev_head *head, const editorial_image_base_set *event, ev_out *out);
void drafting_on_prefix(const ev_view *view, const ev_head *head, const editorial_image_form_set *event, ev_out *out);
void drafting_on_term_added(const ev_view *view, const ev_head *head, const editorial_rule_term *event, ev_out *out);
void drafting_on_cadence(const ev_view *view, const ev_head *head, const editorial_rule_cadence_set *event, ev_out *out);
void drafting_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void drafting_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);

__attribute__((warn_unused_result)) const drafting_state *drafting_read_state(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *drafting_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const rules_state *drafting_read_rules(const ev_view *view);
__attribute__((warn_unused_result)) const posts_state *drafting_read_posts(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *drafting_emit_draft(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *drafting_emit_edit(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool drafting_emit_stale(ev_out *out, const editorial_stale_wanted *event);
__attribute__((warn_unused_result)) unsigned char *drafting_emit_withdraw(ev_out *out, const editorial_note_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool drafting_emit_attn(ev_out *out, const editorial_pub_attention *event);

#endif
