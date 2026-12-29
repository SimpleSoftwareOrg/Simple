#ifndef SYSTEMS_POSTING_EDITORIAL_APPROVAL_WORDS_APPROVAL_WORDS_H
#define SYSTEMS_POSTING_EDITORIAL_APPROVAL_WORDS_APPROVAL_WORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/pub_follow_book/pub_follow_book.h"
#include "systems/posting/editorial/text_signs/text_signs.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    APPROVAL_WORDS_NOT_HELD = 25,
    APPROVAL_WORDS_PICTURE_FORM = 26,
    APPROVAL_WORDS_BEGUN = 27,
    APPROVAL_WORDS_BEING_SENT = 28,
    APPROVAL_WORDS_NO_ROOM = 29,
    APPROVAL_WORDS_NAMED_OFF = 30,
    APPROVAL_WORDS_WHYS = 31,
    APPROVAL_WORDS_MAX = 640
};

typedef enum approval_words_kind {
    APPROVAL_WORDS_NOT_ASKED = 0,
    APPROVAL_WORDS_CANNOT = 1,
    APPROVAL_WORDS_NEEDS_SCHEDULE = 2,
    APPROVAL_WORDS_GOES_OUT = 3,
    APPROVAL_WORDS_CHANGES = 4,
    APPROVAL_WORDS_DOES_NOTHING = 5
} approval_words_kind;

typedef enum approval_words_waits {
    APPROVAL_WORDS_WAITS_NOT = 0,
    APPROVAL_WORDS_WAITS_PERSON = 1,
    APPROVAL_WORDS_WAITS_PLACE = 2,
    APPROVAL_WORDS_WAITS_CHANNEL = 4,
    APPROVAL_WORDS_WAITS_STOPPED = 8,
    APPROVAL_WORDS_WAITS_SWITCH = 16,
    APPROVAL_WORDS_WAITS_OLD = 32,
    APPROVAL_WORDS_WAITS_PAUSE = 64,
    APPROVAL_WORDS_WAITS_KEY = 128
} approval_words_waits;

enum { APPROVAL_WORDS_RULES_BYTES = 4 };

typedef struct approval_words_will {
    uint8_t kind;
    uint8_t why;
    uint8_t waits;
    uint8_t is_lost;
    uint8_t time;
    uint8_t takes_back;
    uint8_t is_missing;
    uint8_t is_channel_too_long;
    pub_follow_hold hold;
    int32_t last_day;
    int32_t day;
    uint8_t rules[APPROVAL_WORDS_RULES_BYTES];
} approval_words_will;

typedef struct approval_words_case {
    const char *lead;
    const uint8_t *post_id;
    const posting_content_state *content;
    const posting_content_approval *found;
    const uint8_t *settle_pub;
    core_str_t typed_number;
    uint8_t why;
    uint8_t composed;
    uint8_t too_long;
    uint8_t online;
    uint8_t state;
    uint8_t form;
    uint8_t is_sending;
    uint8_t all_quiet;
    uint8_t said_change;
    uint8_t is_gone;
    uint8_t is_older_pack;
    uint8_t reserved[1];
    approval_words_will will;
} approval_words_case;

typedef struct approval_words_post {
    const posting_content_state *content;
    const uint8_t *post_id;
    const uint8_t *event_id;
    core_str_t channel_name;
    pub_follow_next next;
    int64_t event_start_utc;
    uint32_t revision;
    uint8_t channel;
    uint8_t state;
    uint8_t reason;
    uint8_t for_send;
    approval_words_will will;
    const uint8_t *week_sum;
} approval_words_post;

__attribute__((warn_unused_result)) bool approval_words_sheet_hash(const approval_words_post *post, const posting_content_approval *found,
                                                                   uint8_t out[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool approval_words_put_hash(posting_view_buf *buf, const approval_words_post *post, const posting_content_approval *found);
__attribute__((warn_unused_result)) uint8_t approval_words_sheet_why(const approval_words_post *post, const posting_content_approval *found,
                                                                     const uint8_t asked[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) int32_t approval_words_sheet_day(const uint8_t asked[EDITORIAL_HASH_BYTES]);
void approval_words_other_day(posting_view_buf *buf, const posting_when_moment *now, const posting_when_moment *then);
void approval_words_refuse_day(posting_view_buf *buf, const posting_when_moment *due, const posting_when_moment *then);
void approval_words_refuse_place(posting_view_buf *buf, const posting_lines_moved *moved, core_str_t channel_name);
typedef struct approval_words_send {
    uint8_t by_itself;
    uint8_t no_time;
    uint8_t no_leaves;
    uint8_t entry_state;
    uint8_t time_outcome;
    uint8_t is_api;
    uint8_t waits;
    uint8_t no_place;
    uint8_t older_live;
    uint8_t reserved[7];
} approval_words_send;

__attribute__((warn_unused_result)) uint8_t approval_words_waits_flags(bool disabled, bool stopped, bool switched_off);
__attribute__((warn_unused_result)) approval_words_will approval_words_will_change(bool is_channel_hold, pub_follow_hold hold, uint8_t waits);
__attribute__((warn_unused_result)) approval_words_will approval_words_will_keep(const approval_words_post *post);
__attribute__((warn_unused_result)) bool approval_words_note_pause(approval_words_will *will, uint64_t left_s);
__attribute__((warn_unused_result)) approval_words_will approval_words_will_send(const approval_words_send *send);
__attribute__((warn_unused_result)) bool approval_words_edit_signs_refused(posting_view_buf *words, core_str_t *text, const text_signs_found *signs,
                                                                           posting_view_buf *room);
void approval_words_put_changed_text(posting_view_buf *words, const text_signs_found *signs, core_str_t text);
__attribute__((warn_unused_result)) bool approval_words_may_approve(const approval_words_post *post, posting_content_approval *found);
__attribute__((warn_unused_result)) bool approval_words_put_refused(posting_view_buf *buf, const approval_words_will *will);
void approval_words_put_after(posting_view_buf *buf, const approval_words_will *will, const posting_when_plan *plan);
void approval_words_put_left(posting_view_buf *buf, pub_follow_hold hold);
void approval_words_put_change_waits(posting_view_buf *buf, uint8_t waits);
void approval_words_put_waits_for(posting_view_buf *buf, uint8_t waits, const posting_when_moment *moment);
__attribute__((warn_unused_result)) const char *approval_words_by_person(void);
__attribute__((warn_unused_result)) posting_lines_moved approval_words_sheet_moved(const approval_words_post *post, const posting_content_approval *found,
                                                                                   const uint8_t asked[EDITORIAL_HASH_BYTES]);
__attribute__((warn_unused_result)) bool approval_words_is_being_sent(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                      uint8_t post_state, uint32_t revision);
__attribute__((warn_unused_result)) bool approval_words_may_plan(const approval_words_post *post, posting_content_approval *found);
__attribute__((warn_unused_result)) bool approval_words_refuse(posting_view_buf *buf, const approval_words_post *post, const char *lead,
                                                               posting_content_approval *found);
__attribute__((warn_unused_result)) bool approval_words_event_hidden(const approval_words_post *post);
__attribute__((warn_unused_result)) bool approval_words_refuse_withdrawn(posting_view_buf *buf, const approval_words_post *post,
                                                                         posting_content_approval *found);
__attribute__((warn_unused_result)) bool approval_words_is_closed_event(const approval_words_post *post);
__attribute__((warn_unused_result)) int64_t approval_words_start(const approval_words_post *post);
void approval_words_say_state(posting_view_buf *buf, uint8_t state, uint8_t reason, bool all_quiet);
__attribute__((warn_unused_result)) bool approval_words_stays_withdrawn(const approval_words_post *post);
__attribute__((warn_unused_result)) bool approval_words_refuse_quiet(posting_view_buf *buf, const approval_words_post *post, const char *lead,
                                                                     posting_content_approval *found);
void approval_words_show(posting_view_buf *buf, const approval_words_post *post, core_str_t text);
void approval_words_show_quiet(posting_view_buf *buf, const approval_words_post *post, core_str_t text, bool all_quiet);
__attribute__((warn_unused_result)) bool approval_words_show_top(posting_view_buf *buf, const approval_words_post *post, core_str_t text);
void approval_words_show_rest(posting_view_buf *buf, const approval_words_post *post, bool all_quiet);
void approval_words_moved_button(posting_view_buf *buf, const posting_content_state *content,
                                 const uint8_t post_id[EDITORIAL_ID_BYTES]);

void approval_words_goes_to(posting_view_buf *buf, const posting_content_state *content, const posting_content_approval *found);
void approval_words_place_line(posting_view_buf *buf, const posting_content_state *content, const posting_content_approval *found, bool was_sent);
void approval_words_put_nowhere(posting_view_buf *buf, const approval_words_post *post);
void approval_words_put_nowhere_note(posting_view_buf *buf, const approval_words_post *post);
void approval_words_nowhere_step(posting_view_buf *buf, const approval_words_post *post);
void approval_words_nowhere_again(posting_view_buf *buf, const approval_words_post *post);
void approval_words_nowhere_held(posting_view_buf *buf, const approval_words_post *post);
void approval_words_nowhere_change(posting_view_buf *buf, uint8_t channel, uint16_t route_id);
void approval_words_nowhere_too_late(posting_view_buf *buf, const approval_words_post *post);
void approval_words_approved_for(posting_view_buf *buf, const approval_words_post *post);
__attribute__((warn_unused_result)) bool approval_words_hidden_online(const approval_words_post *post, const posting_content_approval *found);
void approval_words_hidden(posting_view_buf *buf, const approval_words_post *post);
void approval_words_by_hand(posting_view_buf *buf, core_str_t number);
void approval_words_beside(posting_view_buf *buf, const pub_follow_next *next);
void approval_words_moved(posting_view_buf *buf, const pub_follow_next *next);
void approval_words_times(posting_view_buf *buf, const posting_content_state *content, const uint8_t *event_id);
void approval_words_online(posting_view_buf *buf, const approval_words_case *item);
void approval_words_after_the_yes(posting_view_buf *buf, approval_words_case *item);
void approval_words_picture_stays(posting_view_buf *buf, const posting_content_state *content,
                                  const uint8_t post_id[EDITORIAL_ID_BYTES]);
void approval_words_bare(posting_view_buf *buf, const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool approval_words_no_new_picture(posting_view_buf *buf, const posting_content_state *content,
                                                                       const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool approval_words_closed_for_edit(posting_view_buf *buf, const approval_words_post *post);
__attribute__((warn_unused_result)) bool approval_words_closed_for_edit_quiet(posting_view_buf *buf, const approval_words_post *post, bool all_quiet);
__attribute__((warn_unused_result)) bool approval_words_refuse_stale_reject(posting_view_buf *buf, const approval_words_post *post,
                                                                            posting_content_approval *found, bool all_quiet);
void approval_words_say_schedule_state(posting_view_buf *buf, const approval_words_post *post, posting_content_approval *found, bool all_quiet);
__attribute__((warn_unused_result)) bool approval_words_picture_too_long(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) uint8_t approval_words_picture_form(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]);
void approval_words_picture_unknown(posting_view_buf *buf, const posting_content_state *content,
                                    const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool approval_words_on_its_own(posting_view_buf *buf, const posting_content_state *content,
                                                                   const uint8_t post_id[EDITORIAL_ID_BYTES]);
void approval_words_setup(posting_view_buf *buf, const approval_words_case *item);
void approval_words_other_brands(posting_view_buf *buf, const posting_content_approval *found);
void approval_words_moment(posting_view_buf *buf, const posting_content_state *content, int64_t utc);
__attribute__((warn_unused_result)) bool approval_words_has_zone(const posting_content_state *content);
__attribute__((warn_unused_result)) uint8_t approval_words_send_why(const posting_content_approval *found);
__attribute__((warn_unused_result)) uint8_t approval_words_too_late(const posting_content_approval *found);
__attribute__((warn_unused_result)) uint8_t approval_words_why(const posting_content_approval *found, uint8_t state);
void approval_words_put_why(posting_view_buf *buf, const approval_words_case *item);
void approval_words_say(posting_view_buf *buf, const approval_words_case *item);
__attribute__((warn_unused_result)) const char *approval_words_no_number_way(void);
__attribute__((warn_unused_result)) bool approval_words_call_without_number(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES]);
void approval_words_button(posting_view_buf *buf, const posting_content_button *button);
void approval_words_addresses(posting_view_buf *buf, const posting_content_approval *found);

#endif
