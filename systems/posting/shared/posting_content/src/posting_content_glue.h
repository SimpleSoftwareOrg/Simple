#ifndef SYSTEMS_POSTING_SHARED_POSTING_CONTENT_SRC_POSTING_CONTENT_GLUE_H
#define SYSTEMS_POSTING_SHARED_POSTING_CONTENT_SRC_POSTING_CONTENT_GLUE_H

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/shared/posting_content/posting_content.h"

void posting_content_book_on_draft(void *state, const ev_head *head, const editorial_post_drafted *event,
                                   ev_bytes tail);
void posting_content_book_on_stale(void *state, const ev_head *head, const editorial_post_stale *event);
void posting_content_book_on_appr(void *state, const ev_head *head, const editorial_post_approved *event);
void posting_content_book_on_sched(void *state, const ev_head *head, const editorial_post_scheduled *event);
void posting_content_book_on_missed(void *state, const ev_head *head, const editorial_post_missed *event);
void posting_content_book_on_rej(void *state, const ev_head *head, const editorial_post_rejected *event,
                                 ev_bytes tail);
void posting_content_book_on_wdr(void *state, const ev_head *head, const editorial_post_withdrawn *event,
                                 ev_bytes tail);
void posting_content_book_on_pdue(void *state, const ev_head *head, const editorial_pub_due *event);
void posting_content_book_on_pflt(void *state, const ev_head *head, const editorial_pub_in_flight *event);
void posting_content_book_on_plive(void *state, const ev_head *head, const editorial_pub_live *event,
                                   ev_bytes tail);
void posting_content_book_on_pfail(void *state, const ev_head *head, const editorial_pub_failed *event,
                                   ev_bytes tail);
void posting_content_book_on_punk(void *state, const ev_head *head, const editorial_pub_unknown *event);
void posting_content_book_on_pwait(void *state, const ev_head *head, const editorial_pub_waits_person *event,
                                   ev_bytes tail);
void posting_content_book_on_closed(void *state, const ev_head *head, const editorial_pub_follow_closed *event);
void posting_content_book_on_alert(void *state, const ev_head *head, const editorial_pub_follow_alert *event);
void posting_content_book_on_follow(void *state, const ev_head *head, const editorial_pub_follow_op *event, ev_bytes tail);
void posting_content_book_on_role(void *raw, const ev_head *head, const editorial_posting_editor_set *event);
void posting_content_book_on_cset(void *state, const ev_head *head, const editorial_channel_set *event,
                                  ev_bytes tail);
void posting_content_book_on_cdesc(void *state, const ev_head *head, const editorial_channel_desc *event,
                                   ev_bytes tail);
void posting_content_book_on_rset(void *state, const ev_head *head, const editorial_route_set *event);
void posting_content_book_on_rids(void *state, const ev_head *head, const editorial_route_ids_set *event,
                                  ev_bytes tail);
void posting_content_book_on_rstory(void *state, const ev_head *head, const editorial_route_story_set *event);
void posting_content_book_on_account(void *state, const ev_head *head, const editorial_channel_account *event);
void posting_content_book_on_rform(void *state, const ev_head *head, const editorial_route_form_set *event);
void posting_content_book_on_iform(void *state, const ev_head *head, const editorial_image_form_set *event, ev_bytes tail);
void posting_content_book_on_ibase(void *state, const ev_head *head, const editorial_image_base_set *event,
                                   ev_bytes tail);
void posting_content_book_on_pics(void *raw, const ev_head *head, const editorial_post_images_set *event, ev_bytes tail);
void posting_content_book_on_names(void *raw, const ev_head *head, const editorial_post_names_set *event);
void posting_content_book_on_zone(void *state, const ev_head *head, const editorial_rule_zone_set *event);
void posting_content_book_on_limit(void *raw, const ev_head *head, const editorial_missed_limit_set *event);
void posting_content_book_on_quiet(void *raw, const ev_head *head, const editorial_rule_quiet_date *event);
void posting_content_book_on_unquiet(void *raw, const ev_head *head, const editorial_rule_quiet_date *event);
void posting_content_book_on_cadence(void *raw, const ev_head *head, const editorial_rule_cadence_set *event);
void posting_content_book_on_switch(void *raw, const ev_head *head, const channels_switch_set *event);
void posting_content_book_on_started(void *state, const ev_head *head, const channels_started *event);
void posting_content_book_on_go(void *state, const ev_head *head, const outcall_go *event);
void posting_content_book_on_ended(void *state, const ev_head *head, const channels_ended *event);
void posting_content_book_on_tick(void *state, const ev_head *head, const clock_tick *event);
void posting_content_book_on_eset(void *state, const ev_head *head, const calendar_event_set *event);
void posting_content_book_on_ename(void *state, const ev_head *head, const calendar_put_name *event,
                                   ev_bytes tail);
void posting_content_book_on_eslug(void *state, const ev_head *head, const calendar_put_name *event,
                                   ev_bytes tail);
void posting_content_book_on_edrop(void *state, const ev_head *head, const calendar_drop_event *event);
void posting_content_book_on_ebody(void *state, const ev_head *head, const calendar_event_content_set *event,
                                   ev_bytes tail);
void posting_content_book_on_etix(void *state, const ev_head *head, const calendar_event_tickets_set *event,
                                  ev_bytes tail);
void posting_content_book_on_eimg(void *state, const ev_head *head, const calendar_event_images_set *event,
                                  ev_bytes tail);

#endif
