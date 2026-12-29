#ifndef SYSTEMS_POSTING_EDITORIAL_POSTS_SRC_POSTS_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTS_SRC_POSTS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/posts_book/posts_book_fold.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct posts_scratch {
    posts_draft_req draft_req;
    editorial_post_drafted draft_fact;
    editorial_rejected rejected;
    rules_text_answer text_answer;
    posting_content_approval approval;
} posts_scratch;

__attribute__((warn_unused_result)) bool posts_fold_calendar(posts_state *state, const ev_head *head, const unsigned char *payload);
void posts_posts_on_event_set(posts_state *state, const ev_head *head, const calendar_event_set *event);
void posts_posts_on_event_removed(posts_state *state, const ev_head *head, const calendar_drop_event *event);
void posts_posts_on_tick(posts_state *state, const ev_head *head, const clock_tick *event);
__attribute__((warn_unused_result)) bool posts_fold_event_images(posts_state *state, const ev_head *head, const unsigned char *payload);
void posts_posts_on_event_images(posts_state *state, const ev_head *head,
                                 const calendar_event_images_set *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool posts_fold_post_images(posts_state *state, const ev_head *head, const unsigned char *payload);
void posts_posts_on_post_images(posts_state *state, const ev_head *head, const editorial_post_images_set *event,
                                ev_bytes tail);
void posts_posts_on_pub_live(posts_state *state, const ev_head *head, const editorial_pub_live *event, ev_bytes tail);

void posts_posts_on_post_drafted(posts_state *state, const ev_head *head, const editorial_post_drafted *event,
                                 ev_bytes tail);
void posts_posts_on_post_stale(posts_state *state, const ev_head *head, const editorial_post_stale *event);
void posts_posts_on_post_approved(posts_state *state, const ev_head *head, const editorial_post_approved *event);
void posts_posts_on_post_scheduled(posts_state *state, const ev_head *head, const editorial_post_scheduled *event);
void posts_posts_on_post_rejected(posts_state *state, const ev_head *head, const editorial_post_rejected *event,
                                  ev_bytes tail);
void posts_posts_on_post_withdrawn(posts_state *state, const ev_head *head, const editorial_post_withdrawn *event,
                                   ev_bytes tail);

__attribute__((warn_unused_result)) const posts_state *posts_read_posts(const ev_view *view);
__attribute__((warn_unused_result)) const rules_state *posts_read_rules(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *posts_read_content(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *posts_emit_post_drafted(ev_out *out, const editorial_post_drafted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool posts_emit_post_approved(ev_out *out, const editorial_post_approved *event);
__attribute__((warn_unused_result)) unsigned char *posts_emit_post_rejected(ev_out *out, const editorial_post_rejected *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *posts_emit_post_withdrawn(ev_out *out, const editorial_post_withdrawn *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool posts_emit_post_stale(ev_out *out, const editorial_post_stale *event);
__attribute__((warn_unused_result)) bool posts_emit_schedule_checked(ev_out *out, const editorial_schedule_wanted *event);
__attribute__((warn_unused_result)) bool posts_emit_pub_due_checked(ev_out *out, const editorial_pub_due_wanted *event);
__attribute__((warn_unused_result)) bool posts_emit_rejected(ev_out *out, const editorial_rejected *event);

void posts_on_draft_wanted(const ev_view *view, const ev_head *head, const editorial_draft_wanted *event, ev_out *out);
void posts_on_edit_wanted(const ev_view *view, const ev_head *head, const editorial_draft_wanted *event, ev_out *out);
void posts_on_approve_wanted(const ev_view *view, const ev_head *head, const editorial_approve_wanted *event,
                             ev_out *out);
void posts_on_reject_wanted(const ev_view *view, const ev_head *head, const editorial_note_wanted *event, ev_out *out);
void posts_on_withdraw_wanted(const ev_view *view, const ev_head *head, const editorial_note_wanted *event,
                              ev_out *out);
void posts_on_stale_wanted(const ev_view *view, const ev_head *head, const editorial_stale_wanted *event, ev_out *out);
void posts_on_schedule_wanted(const ev_view *view, const ev_head *head, const editorial_schedule_wanted *event,
                              ev_out *out);
void posts_on_pub_due_wanted(const ev_view *view, const ev_head *head, const editorial_pub_due_wanted *event,
                             ev_out *out);
void posts_on_post_images_set(const ev_view *view, const ev_head *head, const editorial_post_images_set *event, ev_out *out);

#endif
