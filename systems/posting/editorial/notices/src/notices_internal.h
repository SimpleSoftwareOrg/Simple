#ifndef SYSTEMS_POSTING_EDITORIAL_NOTICES_SRC_NOTICES_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_NOTICES_SRC_NOTICES_INTERNAL_H

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/notices/notices.h"

enum {
    NOTICES_SLOT_ALERT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    NOTICES_SLOT_ENDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    NOTICES_SLOT_STORY_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    NOTICES_SLOT_MANUAL_ALERTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    NOTICES_SLOT_JOB_REPORTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    NOTICES_SLOT_NOTICE_ENDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    NOTICES_SLOT_STORE_SEEN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6
};

__attribute__((warn_unused_result)) const posting_alerts_state *notices_read_alerts(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *notices_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const posts_state *notices_read_posts(const ev_view *view);
__attribute__((warn_unused_result)) const publications_book *notices_read_pubs(const ev_view *view);
__attribute__((warn_unused_result)) const drafting_state *notices_read_drafting(const ev_view *view);
__attribute__((warn_unused_result)) const rules_state *notices_read_rules(const ev_view *view);
__attribute__((warn_unused_result)) const pub_follow_state *notices_read_follow(const ev_view *view);
__attribute__((warn_unused_result)) const pub_marks_state *notices_read_marks(const ev_view *view);
__attribute__((warn_unused_result)) const posting_ask_access *notices_read_access(const ev_view *view);
__attribute__((warn_unused_result)) const notices_state *notices_read_notices(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *notices_emit_notices_told(ev_out *out, const editorial_notices_told *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *notices_emit_notice_wanted(ev_out *out, const editorial_notice_wanted *event, uint32_t tail_bytes);

void notices_note_wanted(notices_state *state, const editorial_notice_wanted *event);
void notices_note_set(notices_state *state, const editorial_notices_set *event);
void notices_state_on_clock_tick(notices_state *state, const ev_head *head, const clock_tick *event);
void notices_state_on_clock_wake(notices_state *state, const ev_head *head, const clock_wake *event);

void notices_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void notices_on_notices_set(const ev_view *view, const ev_head *head, const editorial_notices_set *event, ev_out *out);
void notices_on_post_drafted(const ev_view *view, const ev_head *head, const editorial_post_drafted *event, ev_out *out);
void notices_on_post_stale(const ev_view *view, const ev_head *head, const editorial_post_stale *event, ev_out *out);
void notices_on_pub_failed(const ev_view *view, const ev_head *head, const editorial_pub_failed *event, ev_out *out);
void notices_on_pub_waits_person(const ev_view *view, const ev_head *head, const editorial_pub_waits_person *event, ev_out *out);
void notices_on_pub_attention_needed(const ev_view *view, const ev_head *head, const editorial_pub_attention *event, ev_out *out);
void notices_on_pub_follow_alert(const ev_view *view, const ev_head *head, const editorial_pub_follow_alert *event, ev_out *out);
void notices_on_post_missed(const ev_view *view, const ev_head *head, const editorial_post_missed *event, ev_out *out);
void notices_on_week_batch_released(const ev_view *view, const ev_head *head, const editorial_week_batch_released *event, ev_out *out);
void notices_on_alert(const ev_view *view, const ev_head *head, const channels_alert *event, ev_out *out);
void notices_on_ended(const ev_view *view, const ev_head *head, const channels_ended *event, ev_out *out);
void notices_on_story_refused(const ev_view *view, const ev_head *head, const channels_story_refused *event, ev_out *out);
void notices_on_manual_alerted(const ev_view *view, const ev_head *head, const assist_manual_alerted *event, ev_out *out);
void notices_on_job_reported(const ev_view *view, const ev_head *head, const assist_job_reported *event, ev_out *out);
void notices_on_store_seen(const ev_view *view, const ev_head *head, const channels_store_seen *event, ev_out *out);
__attribute__((warn_unused_result)) bool notices_key_comes(const notices_state *state, const channels_store_seen *event);
__attribute__((warn_unused_result)) bool notices_emit_notices_set(ev_out *out, const editorial_notices_set *event);
void notices_on_notice_ended(const ev_view *view, const ev_head *head, const channels_notice_ended *event, ev_out *out);

#endif
