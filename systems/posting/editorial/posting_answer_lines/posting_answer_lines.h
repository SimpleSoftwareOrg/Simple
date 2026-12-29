#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ANSWER_LINES_POSTING_ANSWER_LINES_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ANSWER_LINES_POSTING_ANSWER_LINES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/view/args/args.h"
#include "systems/posting/editorial/alert_lines/alert_lines.h"
#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/change_held/change_held.h"
#include "systems/posting/editorial/drafting_book/drafting_book.h"
#include "systems/posting/editorial/failed_words/failed_words.h"
#include "systems/posting/editorial/held_words/held_words.h"
#include "systems/posting/editorial/live_words/live_words.h"
#include "systems/posting/editorial/lost_words/lost_words.h"
#include "systems/posting/editorial/need_words/need_words.h"
#include "systems/posting/editorial/post_stand/post_stand.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_order/posting_order.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/posts_book/posts_book.h"
#include "systems/posting/editorial/stand_words/stand_words.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    POSTING_ANSWER_LINES_STOPS = 2,
    POSTING_ANSWER_LINES_NEEDS = 16,
    POSTING_ANSWER_LINES_GROUP_BYTES = 256,
    POSTING_ANSWER_LINES_REST_BYTES = 4096,
    POSTING_ANSWER_LINES_WAITING_BYTES = (POSTING_VIEW_GROUPS - 1 + POSTING_ANSWER_LINES_STOPS) * POSTING_ANSWER_LINES_GROUP_BYTES +
                                         POSTING_ANSWER_LINES_NEEDS * POSTING_ALERT_NEED_BYTES + POSTING_ANSWER_LINES_REST_BYTES
};

typedef struct posting_answer_lines_pub_row {
    const uint8_t *pub_id;
    uint32_t revision;
    uint8_t channel;
    uint8_t reserved[3];
} posting_answer_lines_pub_row;

typedef struct posting_answer_lines_draft_join {
    const int64_t *ranks;
    int64_t *out_ranks;
    uint8_t *members;
    uint32_t cap;
    uint8_t channel;
    uint8_t reserved[3];
} posting_answer_lines_draft_join;

typedef struct posting_answer_lines_leaving {
    const uint8_t *pub_id;
    const uint8_t *event_id;
    int64_t changed_us;
    change_held_why why;
    uint8_t channel;
    uint8_t asks_nothing;
    uint8_t goes_alone;
    uint8_t reserved;
} posting_answer_lines_leaving;

typedef struct posting_answer_lines_need_out {
    const need_words_post *post;
    const uint8_t *lost_pub_id;
    const uint8_t *gone_pub_id;
    const char *why_label;
    const char *step_label;
    const char *end;
    posting_part why_part;
    posting_part step_part;
    uint8_t need;
    uint8_t older_message;
    uint8_t is_show;
    uint8_t service_closed;
    uint8_t reserved[4];
} posting_answer_lines_need_out;

void posting_answer_lines_put_written(posting_view_buf *buf, const posting_content_state *content,
                                      const posts_entry *entry);
void posting_answer_lines_put_replaced(posting_view_buf *buf, const posting_content_state *content,
                                       const posts_state *posts, const editorial_posting_answered *answer);
void posting_answer_lines_put_show_head(posting_view_buf *buf, const posts_entry *entry);
void posting_answer_lines_put_wanted_again(posting_view_buf *buf, const posting_content_state *content,
                                           int64_t since_us, uint8_t withdrawn_for);
void posting_answer_lines_put_pub_prefix(posting_view_buf *buf, const posting_answer_lines_pub_row *row);
void posting_answer_lines_put_more_pubs(posting_view_buf *buf, size_t total, size_t shown);
void posting_answer_lines_put_service_gone(posting_view_buf *buf, const posting_content_state *content,
                                           int64_t found_utc);
void posting_answer_lines_put_gone(posting_view_buf *buf, core_str_t number, bool is_typed);
void posting_answer_lines_put_left_typed(posting_view_buf *buf, core_str_t number, bool not_found);
void posting_answer_lines_put_what_differs(posting_view_buf *buf, const posting_content_state *content,
                                           const uint8_t pub_id[EDITORIAL_ID_BYTES]);

void posting_answer_lines_end_waiting(posting_view_buf *buf);
void posting_answer_lines_append_needs(posting_view_buf *buf, const posting_alerts_state *alerts,
                                       const posts_state *posts, size_t max_shown);
__attribute__((warn_unused_result)) uint32_t posting_answer_lines_draft_leader(const int64_t *ranks, const uint8_t *members, uint32_t cap,
                                                                               uint8_t channel);
void posting_answer_lines_join_drafts(const posting_answer_lines_draft_join *join);
void posting_answer_lines_alert_id(posting_view_buf *buf, const posting_alert_record *record,
                                   const uint8_t *event_id);
void posting_answer_lines_alert_addr(posting_view_buf *buf, core_str_t address, core_str_t remote_id,
                                     bool is_refusal);
void posting_answer_lines_put_alerts_head(posting_view_buf *buf, size_t total, uint32_t dropped);
void posting_answer_lines_put_leaving_alert(posting_view_buf *buf, const posting_answer_lines_leaving *info);
__attribute__((warn_unused_result)) bool posting_answer_lines_has_own_alert(const posting_alerts_state *alerts,
                                                                            const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void posting_answer_lines_put_answer_step(posting_view_buf *buf, uint8_t state,
                                          const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                          const uint8_t post_id[EDITORIAL_ID_BYTES]);
void posting_answer_lines_put_lost_pub(posting_view_buf *buf, bool is_edit, bool waits_person, bool with_parts);
void posting_answer_lines_put_refused_change_reason(posting_view_buf *buf);
void posting_answer_lines_put_seen_not_found(posting_view_buf *buf, bool with_step, bool with_parts);
void posting_answer_lines_not_found_row(posting_view_buf *buf, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                                 const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t channel);
void posting_answer_lines_put_settle_show(posting_view_buf *buf, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                          const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_answer_lines_put_missed_action(posting_view_buf *buf, const posting_alert_record *record);
void posting_answer_lines_put_left_reason(posting_view_buf *buf, bool is_double, core_str_t remote_id);
void posting_answer_lines_put_double_left(posting_view_buf *buf, const live_words_case *item,
                                          const uint8_t pub_id[EDITORIAL_ID_BYTES]);
void posting_answer_lines_put_desk_note(posting_view_buf *buf, core_str_t note);
void posting_answer_lines_put_looks_count(posting_view_buf *buf, uint32_t total);

extern const posting_group_wait posting_answer_lines_stops[POSTING_ANSWER_LINES_STOPS];

void posting_answer_lines_name_stop(const posting_alerts_state *alerts, const posting_group *group, posting_group_line *line);
__attribute__((warn_unused_result)) const char *posting_answer_lines_key_step(const posting_alerts_state *alerts, uint8_t channel);
__attribute__((warn_unused_result)) bool posting_answer_lines_stays_off(const posting_alerts_state *alerts, uint8_t channel);
__attribute__((warn_unused_result)) posting_group_line posting_answer_lines_read_stop(const posting_alerts_state *alerts, size_t index, posting_group *group);
void posting_answer_lines_scan_stops(const posting_alerts_state *alerts, uint8_t kind, posting_group *group);
__attribute__((warn_unused_result)) int64_t posting_answer_lines_where_rank(const posts_entry *entry);
void posting_answer_lines_offer_of_event(const posts_state *posts, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                         posting_order_page *page);
void posting_answer_lines_where_head(posting_view_buf *buf, const posts_entry *entry);
void posting_answer_lines_where_stop(posting_view_buf *buf, uint8_t reason, uint16_t site_id);
void posting_answer_lines_where_gone(posting_view_buf *buf, bool is_typed, int64_t gone_utc);
void posting_answer_lines_where_blob(posting_view_buf *buf, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                     size_t total);
void posting_answer_lines_where_ref(posting_view_buf *buf, const uint8_t hash[IO_HASH_BYTES],
                                    uint32_t list_len, bool truncated);
__attribute__((warn_unused_result)) bool posting_answer_lines_say_new_place(posting_view_buf *buf, const posts_state *posts,
                                                                            const drafting_state *drafting, core_str_t line);
void posting_answer_lines_put_shown_day(posting_view_buf *buf, const posting_when_moment *shown);
void posting_answer_lines_note_told(const posting_alerts_state *alerts, const posts_state *posts, uint8_t post_told[POSTS_CAP]);
__attribute__((warn_unused_result)) size_t posting_answer_lines_count_ranked(const int64_t *post_rank, size_t post_cap,
                                                                             const int64_t *pub_rank, size_t pub_cap);
void posting_answer_lines_put_waiting_head(posting_view_buf *buf, size_t total);
__attribute__((warn_unused_result)) posting_part posting_answer_lines_label_part(const char *label);
void posting_answer_lines_put_label(posting_view_buf *buf, posting_part part, const char *label);
void posting_answer_lines_put_older(posting_view_buf *buf, const posting_answer_lines_need_out *out);
__attribute__((warn_unused_result)) bool posting_answer_lines_put_need_or_older(posting_view_buf *buf, const posting_answer_lines_need_out *out);
void posting_answer_lines_put_need_text(posting_view_buf *buf, const posting_answer_lines_need_out *out);
enum {
    POSTING_ANSWER_LINES_APPROVE_NOT_ASKED = 0,
    POSTING_ANSWER_LINES_APPROVE_TAKES = 1,
    POSTING_ANSWER_LINES_APPROVE_REFUSES = 2
};

__attribute__((warn_unused_result)) lost_words_step posting_answer_lines_guard_draft(lost_words_step step, uint8_t state,
                                                                                     uint8_t verdict, uint8_t older_message);
__attribute__((warn_unused_result)) lost_words_step posting_answer_lines_deny_draft(lost_words_step step, uint8_t state,
                                                                                    bool is_refused, uint8_t older_message);
__attribute__((warn_unused_result)) bool posting_answer_lines_is_deny_do(core_str_t todo);
void posting_answer_lines_deny_do(posting_view_buf *buf, lost_words_step step);
void posting_answer_lines_put_seen(posting_view_buf *buf, uint32_t confirmed,
                                   bool unseen, bool is_business);
void posting_answer_lines_put_seen_by(posting_view_buf *buf, const posting_content_state *content, uint32_t person, int64_t said_utc);
void posting_answer_lines_put_seen_post(posting_view_buf *buf, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t channel);
void posting_answer_lines_put_seen_more(posting_view_buf *buf, uint32_t total, uint32_t shown);
void posting_answer_lines_put_unseen(posting_view_buf *buf, uint32_t total, uint32_t reviewed);
__attribute__((warn_unused_result)) bool posting_answer_lines_say_scheduled(posting_view_buf *buf, const posting_when_plan *plan,
                                                                            bool leaves_batch);

void posting_answer_lines_put_step(posting_view_buf *buf, const lost_words_step *step,
                                   const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_answer_lines_mark_missed(posting_view_buf *buf, const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_answer_lines_about_message(const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_answer_lines_is_refused_change(const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_answer_lines_is_waiting_draft(const posting_alert_record *record, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_answer_lines_about_text(const posting_alert_record *record, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_answer_lines_tells_a_changed_event(const posting_alert_record *record);
void posting_answer_lines_put_proposed(posting_view_buf *buf, const posting_when_plan *plan);
__attribute__((warn_unused_result)) lost_words_step posting_answer_lines_step_on_its_way(const posting_content_state *content,
                                                                                         const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_answer_lines_may_change_what_came(const posting_content_state *content, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_answer_lines_can_go_out_beside(const posting_content_state *content, const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_answer_lines_is_for_a_new_post(const posting_content_state *content, const posts_entry *entry);
void posting_answer_lines_put_right_event(posting_view_buf *buf, const posting_content_state *content,
                                          const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_answer_lines_changes_a_live_post(const posting_content_state *content, const posts_entry *entry);
void posting_answer_lines_put_halted_bot(posting_view_buf *buf, const posting_content_state *content,
                                         const posting_alert_record *record);
void posting_answer_lines_put_stand_step(posting_view_buf *buf, const post_stand *stand,
                                         const stand_words_step *words, core_str_t number);
void posting_answer_lines_put_step_of(posting_view_buf *buf, const post_stand *stand, const char *action,
                                      const uint8_t post_id[EDITORIAL_ID_BYTES]);

typedef struct posting_answer_lines_impact {
    uint32_t count;
    uint8_t channel;
    uint8_t reserved[3];
    const uint8_t *post_id;
    core_str_t channel_name;
    core_str_t when;
} posting_answer_lines_impact;

__attribute__((warn_unused_result)) bool posting_answer_lines_read_channel(args_reader *reader, editorial_channel_set *item, core_str_t *name);
__attribute__((warn_unused_result)) bool posting_answer_lines_read_desc(args_reader *reader, editorial_channel_desc *item, core_str_t *name);
__attribute__((warn_unused_result)) const char *posting_answer_lines_setup_desc_limit_err(const editorial_channel_desc *item);
__attribute__((warn_unused_result)) bool posting_answer_lines_read_route(args_reader *reader, editorial_route_set *item);
__attribute__((warn_unused_result)) bool posting_answer_lines_setup_collect_route_ids(args_reader *reader, editorial_route_ids_set *item,
                                                                                      unsigned char *emit_buf, uint32_t *tail_len);
__attribute__((warn_unused_result)) const char *posting_answer_lines_setup_id_refusal(uint8_t kind, core_str_t value);
__attribute__((warn_unused_result)) bool posting_answer_lines_read_zone(args_reader *reader, editorial_rule_zone_set *item);
__attribute__((warn_unused_result)) bool posting_answer_lines_read_cadence(args_reader *reader, editorial_rule_cadence_set *item);
__attribute__((warn_unused_result)) bool posting_answer_lines_read_slot_id(args_reader *reader, uint8_t event_id[EDITORIAL_ID_BYTES],
                                             uint8_t *channel);
__attribute__((warn_unused_result)) bool posting_answer_lines_setup_parse_section(args_reader *reader, uint8_t *out);
void posting_answer_lines_held_by_it(posting_view_buf *buf, const posting_answer_lines_impact *info);
void posting_answer_lines_online_with_it(posting_view_buf *buf, const posting_answer_lines_impact *info);

typedef struct posting_answer_lines_limits {
    uint32_t missed;
    uint16_t window;
    bool has_missed;
    bool has_window;
} posting_answer_lines_limits;

__attribute__((warn_unused_result)) bool posting_answer_lines_read_limits(args_reader *reader, posting_answer_lines_limits *out);
__attribute__((warn_unused_result)) bool posting_answer_lines_read_editor(args_reader *reader, editorial_posting_editor_set *out);
__attribute__((warn_unused_result)) bool posting_answer_lines_read_approver(args_reader *reader, editorial_posting_approver_set *out);
void posting_answer_lines_put_tail_parts(posting_view_buf *buf, const char *channel_label,
                                         core_str_t channel, bool is_test);
void posting_answer_lines_put_stopped_text(posting_view_buf *buf, const posting_alert_record *stop,
                                           change_held_why why, bool wanted);
void posting_answer_lines_put_no_action(posting_view_buf *buf, const char *no_step);
void posting_answer_lines_put_not_deleted(posting_view_buf *buf);
void posting_answer_lines_put_show_channel(posting_view_buf *buf, core_str_t channel);
__attribute__((warn_unused_result)) bool posting_answer_lines_setup_is_other_rule(core_str_t kind);
__attribute__((warn_unused_result)) const char *posting_answer_lines_too_long_why(void);
__attribute__((warn_unused_result)) lost_words_step posting_answer_lines_too_long_step(uint8_t state);
__attribute__((warn_unused_result)) bool posting_answer_lines_text_too_long(const posting_content_state *content, const posts_entry *entry,
                                                                            core_str_t text, uint8_t pub_mode);
void posting_answer_lines_fill_too_long(const posting_content_state *content, const posts_entry *entry, core_str_t text,
                                        answer_words_item *item);
void posting_answer_lines_refuse_too_long(posting_view_buf *buf, const posting_content_state *content,
                                          const posts_entry *entry, core_str_t text);
void posting_answer_lines_put_too_long_row(posting_view_buf *buf, const posts_entry *entry);
__attribute__((warn_unused_result)) lost_words_step posting_answer_lines_plan_step(const posting_content_state *content, const posts_entry *entry,
                                                                                   posting_content_approval *found, lost_words_step step);
__attribute__((warn_unused_result)) approval_words_will posting_answer_lines_refuse_will(uint8_t why, bool may, bool is_too_long);
typedef struct posting_answer_lines_wait_head {
    const uint8_t *pub_id;
    const uint8_t *post_id;
    const char *state;
    uint32_t revision;
    uint8_t channel;
    uint8_t reserved[3];
} posting_answer_lines_wait_head;

typedef struct posting_answer_lines_leaving_wait {
    const uint8_t *pub_id;
    change_held_why why;
    uint8_t asks_nothing;
    uint8_t goes_alone;
    uint8_t channel;
    uint8_t reserved;
} posting_answer_lines_leaving_wait;

void posting_answer_lines_step_leaving(posting_view_buf *buf, const posting_answer_lines_leaving_wait *wait);

void posting_answer_lines_put_text_refusal(posting_view_buf *buf, const posting_content_state *content,
                                           const posts_entry *entry, const answer_words_refusal *refusal);
void posting_answer_lines_put_quiet_row(posting_view_buf *buf, uint8_t state,
                                        const uint8_t post_id[EDITORIAL_ID_BYTES], const lost_words_step *step);
__attribute__((warn_unused_result)) const char *posting_answer_lines_alert_action_step(posting_view_buf *buf, const posting_parts *parts,
                                                                                       const posting_alert_record *refused);
__attribute__((warn_unused_result)) bool posting_answer_lines_is_text_reason(uint8_t reason);
void posting_answer_lines_put_wait_head(posting_view_buf *buf, const posting_answer_lines_wait_head *head);
void posting_answer_lines_leaving_notice(posting_view_buf *buf, const posting_answer_lines_leaving_wait *wait);
__attribute__((warn_unused_result)) bool posting_answer_lines_put_edit_tail(posting_view_buf *buf, const text_signs_found *signs,
                                                                            const editorial_posting_edit_blob *event, core_str_t text);
void posting_answer_lines_put_wait_missing(posting_view_buf *buf, const lost_words_step *step,
                                           const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t count);
void posting_answer_lines_put_lost_do(posting_view_buf *buf, const lost_words_step *step);
typedef struct posting_answer_lines_edit {
    const editorial_post_drafted *fact;
    const char *text;
    bool is_new_picture;
    uint8_t reserved[7];
} posting_answer_lines_edit;

__attribute__((warn_unused_result)) uint8_t posting_answer_lines_refuse_edit_head(posting_view_buf *buf, const posting_content_state *content,
                                                                                  const posting_answer_lines_edit *edit);
void posting_answer_lines_append_stamp(posting_view_buf *buf, int64_t stamp_us);
void posting_answer_lines_fill_need_pictures(const posting_content_state *content, const posts_entry *entry,
                                             need_words_post *post);
__attribute__((warn_unused_result)) bool posting_answer_lines_is_kept(const drafting_state *drafting, const posts_entry *entry);
void posting_answer_lines_pack_instruction(posting_view_buf *buf, bool is_ahead);
void posting_answer_lines_put_held_reason_head(posting_view_buf *buf, uint32_t approved, uint32_t total);
void posting_answer_lines_halted_deletion_row(posting_view_buf *buf, const posting_content_state *content,
                                              const posting_alert_record *record);
__attribute__((warn_unused_result)) bool posting_answer_lines_put_wait_step_part(posting_view_buf *buf, const lost_words_step *step,
                                                                                 const posts_entry *entry);
__attribute__((warn_unused_result)) bool posting_answer_lines_begun_step(const posting_alert_record *record, bool is_ahead, lost_words_step *step);
typedef struct posting_answer_lines_labels {
    const char *why;
    const char *step;
    const char *end;
    bool is_show;
} posting_answer_lines_labels;

__attribute__((warn_unused_result)) posting_answer_lines_need_out posting_answer_lines_need_out_of(const need_words_post *post,
                                                                                                   const posting_answer_lines_labels *labels,
                                                                                                   uint8_t need);
void posting_answer_lines_put_not_changed_words(posting_view_buf *buf, bool is_by_hand);
__attribute__((warn_unused_result)) lost_words_step posting_answer_lines_quiet_step(void);
__attribute__((warn_unused_result)) lost_words_step posting_answer_lines_quiet_all_step(void);
__attribute__((warn_unused_result)) const char *posting_answer_lines_planned_all_quiet_todo(bool is_too_long);
__attribute__((warn_unused_result)) bool posting_answer_lines_held_names_a_day(held_words_row row);
__attribute__((warn_unused_result)) const char *posting_answer_lines_all_quiet_todo(const lost_words_step *step);
__attribute__((warn_unused_result)) uint8_t posting_answer_lines_after_live_state(const posting_alert_record *after, bool has_typed,
                                                                                  const uint8_t **out_gone);
__attribute__((warn_unused_result)) const posting_answer_lines_labels *posting_answer_lines_need_labels(bool is_picture);
void posting_answer_lines_failed_show(posting_view_buf *buf, const failed_words_case *item,
                                      uint8_t state, bool is_too_long);
__attribute__((warn_unused_result)) lost_words_step posting_answer_lines_hand_step(const posting_content_state *content,
                                                                                   const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                                   const uint8_t pub_id[EDITORIAL_ID_BYTES], bool is_unsent);
void posting_answer_lines_side_note(posting_view_buf *buf, const posting_content_state *content, uint8_t channel);
__attribute__((warn_unused_result)) bool posting_answer_lines_state_closed(uint8_t state, bool has_missed, uint8_t phase);
__attribute__((warn_unused_result)) bool posting_answer_lines_state_too_late(const posts_entry *entry, bool can_correct, uint8_t phase);
__attribute__((warn_unused_result)) lost_words_step posting_answer_lines_missed_default(void);
__attribute__((warn_unused_result)) uint8_t posting_answer_lines_entry_phase(const posting_content_state *content, const posts_entry *entry,
                                                                             int64_t now_utc);
__attribute__((warn_unused_result)) int64_t posting_answer_lines_entry_rank(const posting_content_state *content, const posts_entry *entry,
                                                                            int64_t now_utc);

#endif
