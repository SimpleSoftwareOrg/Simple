#ifndef SYSTEMS_POSTING_SHARED_POSTING_BOOK_POSTING_BOOK_H
#define SYSTEMS_POSTING_SHARED_POSTING_BOOK_POSTING_BOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/posting_approval/posting_button.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"
#include "systems/posting/shared/posting_route/posting_route.h"

enum {
    POSTING_BOOK_POSTS = 2048,
    POSTING_BOOK_PUBS = 4096,
    POSTING_BOOK_SEATS = 128,
    POSTING_BOOK_SEAT_WORDS = POSTING_BOOK_SEATS / 64,
    POSTING_BOOK_ID_BYTES = 16,
    POSTING_BOOK_HASH_BYTES = 32,
    POSTING_BOOK_AROUND_BYTES = 16,
    POSTING_BOOK_LANG_BYTES = 2,
    POSTING_BOOK_IMAGES_BYTES = 128,
    POSTING_BOOK_PICTURE_SETS = 4,
    POSTING_BOOK_TEXT_MAX = 8192,
    POSTING_BOOK_REMOTE_ID_MAX = 128,
    POSTING_BOOK_LIVE_KEPT = 2,
    POSTING_BOOK_LIVE_LEAVING = 3
};

typedef enum posting_book_state {
    POSTING_BOOK_POST_DRAFT = 1,
    POSTING_BOOK_POST_STALE = 2,
    POSTING_BOOK_POST_APPROVED = 3,
    POSTING_BOOK_POST_SCHEDULED = 4,
    POSTING_BOOK_POST_REJECTED = 5,
    POSTING_BOOK_POST_WITHDRAWN = 6,
    POSTING_BOOK_PUB_DUE = 1,
    POSTING_BOOK_PUB_IN_FLIGHT = 2,
    POSTING_BOOK_PUB_LIVE = 3,
    POSTING_BOOK_PUB_FAILED = 4,
    POSTING_BOOK_PUB_UNKNOWN = 5,
    POSTING_BOOK_PUB_WAITS = 6,
    POSTING_BOOK_WAIT_MANUAL = 1,
    POSTING_BOOK_WAIT_UNKNOWN = 2,
    POSTING_BOOK_WAIT_CHALLENGE = 3,
    POSTING_BOOK_WAIT_AUTH_FAILED = 4,
    POSTING_BOOK_WAIT_DESK_CONTENT = 5,
    POSTING_BOOK_MODE_API = 1,
    POSTING_BOOK_MODE_DESK = 3
} posting_book_state;

typedef enum posting_book_deletion {
    POSTING_BOOK_DELETION_NONE = 0,
    POSTING_BOOK_DELETION_RUNS = 1,
    POSTING_BOOK_DELETION_LOST = 2,
    POSTING_BOOK_DELETION_REFUSED = 3,
    POSTING_BOOK_DELETION_NOT_POSSIBLE = 4,
    POSTING_BOOK_DELETION_KEPT = 5
} posting_book_deletion;

typedef enum posting_book_change {
    POSTING_BOOK_CHANGE_NONE = 0,
    POSTING_BOOK_CHANGE_CALL_OUT = 1,
    POSTING_BOOK_CHANGE_SENT = 2,
    POSTING_BOOK_CHANGE_UNSENT = 3
} posting_book_change;

enum {
    POSTING_BOOK_NAMES_KEPT = 0,
    POSTING_BOOK_NAMES_OVER = 1,
    POSTING_BOOK_NAMES_UNKNOWN = 2
};

typedef enum posting_book_call {
    POSTING_BOOK_CALL_LEFT_NOTHING = 0,
    POSTING_BOOK_CALL_ANSWERED_LIVE = 1,
    POSTING_BOOK_CALL_LOST = 2
} posting_book_call;

typedef enum posting_book_out {
    POSTING_BOOK_OUT_NONE = 0,
    POSTING_BOOK_OUT_MAYBE = 1,
    POSTING_BOOK_OUT_LEAVING = 2,
    POSTING_BOOK_OUT_ONLINE = 3
} posting_book_out;

typedef struct posting_book_question {
    const uint8_t *post_id;
    const uint8_t *own_pub_id;
    uint32_t own_revision;
    uint8_t channel;
    uint8_t reserved[3];
} posting_book_question;

typedef struct posting_book_send {
    const uint8_t *post_id;
    uint32_t revision;
    uint8_t with_answer;
    uint8_t reserved[3];
} posting_book_send;

typedef enum posting_book_kept_state {
    POSTING_BOOK_KEPT_NOT = 0,
    POSTING_BOOK_KEPT_HASH = 1,
    POSTING_BOOK_KEPT_NO_HASH = 2
} posting_book_kept_state;

typedef struct posting_book_kept_hash {
    uint8_t hash[POSTING_BOOK_HASH_BYTES];
    uint8_t around[POSTING_BOOK_AROUND_BYTES];
    uint8_t state;
    uint8_t reserved[7];
} posting_book_kept_hash;

typedef struct posting_book_picture_set {
    uint64_t mark;
    int64_t since_utc;
} posting_book_picture_set;

typedef struct posting_book_seats {
    uint64_t words[POSTING_BOOK_SEAT_WORDS];
} posting_book_seats;

typedef struct posting_book_post {
    uint8_t post_id[POSTING_BOOK_ID_BYTES];
    uint8_t event_id[POSTING_BOOK_ID_BYTES];
    uint8_t approved_hash[POSTING_BOOK_HASH_BYTES];
    uint8_t approved_around[POSTING_BOOK_AROUND_BYTES];
    uint64_t order;
    posting_book_seats week_events;
    int64_t event_start_utc;
    int64_t due_utc;
    int64_t pictures_utc;
    int64_t picture_since_utc;
    posting_book_picture_set picture_sets[POSTING_BOOK_PICTURE_SETS];
    uint32_t revision;
    uint16_t text_bytes;
    uint8_t channel;
    uint8_t brand;
    uint8_t kind;
    uint8_t image_count;
    char lang[POSTING_BOOK_LANG_BYTES];
    uint8_t state;
    uint8_t has_approval;
    uint8_t used;
    uint8_t lost_why;
    char images[POSTING_BOOK_IMAGES_BYTES];
    char text[POSTING_BOOK_TEXT_MAX];
    posting_content_button approved_button;
    uint8_t approval_form;
    uint8_t button_known;
    uint8_t is_live;
    uint8_t older_live;
    uint8_t missed;
    uint8_t earlier_why;
    uint8_t live_picture;
    uint8_t sent_again;
    uint8_t held;
    uint8_t is_kept_back;
    uint8_t names_lost;
    posting_route_setup setup;
    posting_book_kept_hash kept;
} posting_book_post;

typedef enum posting_book_sent_part {
    POSTING_BOOK_SENT_START = 1,
    POSTING_BOOK_SENT_TITLE = 2,
    POSTING_BOOK_SENT_TEXT = 4,
    POSTING_BOOK_SENT_PLACE = 8
} posting_book_sent_part;

typedef struct posting_book_sent {
    int64_t start_utc;
    uint8_t title_hash[POSTING_BOOK_HASH_BYTES];
    uint8_t text_hash[POSTING_BOOK_HASH_BYTES];
    uint8_t opening_hash[POSTING_BOOK_HASH_BYTES];
    uint8_t opening_bytes;
    uint8_t known;
    uint8_t seen;
    uint8_t withdrawn_for;
    uint8_t is_under_way;
    uint8_t held_why;
    uint8_t has_left;
    uint8_t reserved;
    posting_route_ids place;
} posting_book_sent;

typedef struct posting_book_words {
    const posting_book_post *post;
    const char *title;
    const posting_route_ids *place;
    uint32_t title_bytes;
    uint8_t has_title;
    uint8_t has_start;
    uint8_t is_test;
    uint8_t reserved;
} posting_book_words;

typedef struct posting_book_pub {
    uint8_t pub_id[POSTING_BOOK_ID_BYTES];
    uint8_t post_id[POSTING_BOOK_ID_BYTES];
    int64_t due_utc;
    uint64_t order;
    uint32_t revision;
    uint16_t remote_id_bytes;
    uint8_t channel;
    uint8_t mode;
    uint8_t state;
    uint8_t retryable;
    uint8_t is_final;
    uint8_t used;
    uint8_t has_picture;
    uint8_t wait_reason;
    uint8_t is_answered;
    uint8_t is_closed;
    uint8_t is_call_out;
    uint8_t is_lost;
    uint8_t deletion;
    uint8_t is_replaced;
    uint8_t change;
    uint8_t is_handed;
    uint8_t is_unnumbered;
    char remote_id[POSTING_BOOK_REMOTE_ID_MAX];
    posting_book_sent sent;
} posting_book_pub;

__attribute__((warn_unused_result)) bool posting_book_is_looked_for(uint8_t pub_state, uint8_t mode);

typedef struct posting_book_answer {
    const posting_book_pub *pub;
    posting_book_out out;
    uint8_t is_unwanted;
    uint8_t has_room;
    uint8_t has_own_row;
    uint8_t has_messages;
} posting_book_answer;

typedef struct posting_book_new_post {
    const uint8_t *post_id;
    const uint8_t *event_id;
    const char *images;
    const char *lang;
    const unsigned char *text;
    int64_t event_start_utc;
    uint64_t order;
    uint32_t revision;
    uint16_t text_bytes;
    uint8_t channel;
    uint8_t brand;
    uint8_t kind;
    uint8_t image_count;
    uint8_t reserved[6];
} posting_book_new_post;

typedef struct posting_book_new_pub {
    const uint8_t *pub_id;
    const uint8_t *post_id;
    int64_t due_utc;
    uint64_t order;
    uint32_t revision;
    uint8_t channel;
    uint8_t mode;
    uint8_t reserved[2];
} posting_book_new_pub;

typedef struct posting_book_counts {
    uint32_t posts_used;
    uint32_t pubs_used;
    uint32_t pubs_final;
} posting_book_counts;

__attribute__((warn_unused_result)) bool posting_book_seats_have(const posting_book_seats *seats, uint32_t seat);
void posting_book_seats_put(posting_book_seats *seats, uint32_t seat, bool is_in);
__attribute__((warn_unused_result)) uint32_t posting_book_find_post(const posting_book_post *posts, const uint8_t post_id[POSTING_BOOK_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t posting_book_find_pub(const posting_book_pub *pubs, const uint8_t pub_id[POSTING_BOOK_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t posting_book_place_post(const posting_book_post *posts, const uint8_t post_id[POSTING_BOOK_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t posting_book_place_pub(const posting_book_pub *pubs, const uint8_t pub_id[POSTING_BOOK_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t posting_book_find_revision(const posting_book_post *posts, const uint8_t post_id[POSTING_BOOK_ID_BYTES],
                                                                        uint32_t revision);
__attribute__((warn_unused_result)) posting_book_counts posting_book_count(const posting_book_post *posts, const posting_book_pub *pubs);
__attribute__((warn_unused_result)) bool posting_book_is_unclear(const posting_book_pub *pub, bool with_answer);
__attribute__((warn_unused_result)) const uint8_t *posting_book_other_send(const posting_book_pub *pubs, const posting_book_send *send);
__attribute__((warn_unused_result)) bool posting_book_is_being_sent(const posting_book_pub *pubs, const uint8_t post_id[POSTING_BOOK_ID_BYTES],
                                                                    uint32_t own_revision);
__attribute__((warn_unused_result)) bool posting_book_withdrawn_send(const posting_book_pub *pubs, const uint8_t post_id[POSTING_BOOK_ID_BYTES],
                                                                     uint32_t revision);
__attribute__((warn_unused_result)) bool posting_book_is_out(const posting_book_pub *pub);
__attribute__((warn_unused_result)) const posting_book_pub *posting_book_online(const posting_book_pub *pubs, const uint8_t post_id[POSTING_BOOK_ID_BYTES]);
__attribute__((warn_unused_result)) const posting_book_sent *posting_book_sent_online(const posting_book_pub *pubs,
                                                                                      const uint8_t post_id[POSTING_BOOK_ID_BYTES]);
__attribute__((warn_unused_result)) const uint8_t *posting_book_without_number(const posting_book_pub *pubs, const posting_book_post *post);
__attribute__((warn_unused_result)) const posting_book_pub *posting_book_message_of(const posting_book_pub *pubs, const posting_book_pub *pub);
__attribute__((warn_unused_result)) const posting_route_ids *posting_book_sent_place(const posting_book_pub *pub);
void posting_book_start_revision(posting_book_post *post, const uint8_t post_id[POSTING_BOOK_ID_BYTES]);
void posting_book_fill_sent(posting_book_sent *sent, const posting_book_words *words);
void posting_book_note_live(posting_book_post *posts, const posting_book_pub *pub);
void posting_book_set_number(posting_book_pub *pub, const void *number, uint16_t number_bytes);

__attribute__((warn_unused_result)) posting_book_answer posting_book_out_of(const posting_book_pub *pubs, const posting_book_question *question);
__attribute__((warn_unused_result)) posting_book_answer posting_book_out_of_text(const posting_book_pub *pubs, const posting_book_post *post);
__attribute__((warn_unused_result)) posting_book_answer posting_book_out_of_message(const posting_book_pub *pubs, uint32_t slot);
__attribute__((warn_unused_result)) uint8_t posting_book_older_live(const posting_book_pub *pubs, const posting_book_post *post,
                                                                    const posting_book_answer *answer);
void posting_book_note_call(posting_book_pub *pub);
void posting_book_note_call_ended(posting_book_pub *pub, posting_book_call end);
void posting_book_note_settled(posting_book_pub *pub);
void posting_book_note_arrived(posting_book_pub *pub);
void posting_book_take_live(posting_book_pub *pubs, posting_book_pub *pub, const void *number, uint16_t number_bytes);
void posting_book_note_deletion(posting_book_pub *pub, posting_book_deletion deletion);
void posting_book_note_unwanted(posting_book_pub *pubs, const uint8_t post_id[POSTING_BOOK_ID_BYTES], bool can_delete);
void posting_book_note_handed(posting_book_pub *pubs, uint8_t channel);
void posting_book_plan(posting_book_post *post, int64_t due_utc);
void posting_book_keep_back(posting_book_post *posts, uint8_t channel, const posting_channel_mode_change *change);
void posting_book_note_late_change(posting_book_pub *pubs, posting_book_pub *change);
void posting_book_note_change(posting_book_pub *pub, posting_book_change change);
void posting_book_note_given_up(posting_book_pub *pub);
void posting_book_note_not_there(posting_book_pub *pub);
void posting_book_note_replaced(posting_book_pub *pubs, const uint8_t pub_id[POSTING_BOOK_ID_BYTES]);
void posting_book_note_approved(posting_book_pub *pubs, const uint8_t post_id[POSTING_BOOK_ID_BYTES], bool is_change);

void posting_book_start_post(posting_book_post *post, const posting_book_new_post *draft);
__attribute__((warn_unused_result)) bool posting_book_start_pub(posting_book_pub *pub, const posting_book_new_pub *send);
void posting_book_note_again(posting_book_post *posts, const posting_book_pub *pub);
void posting_book_note_withdrawn(posting_book_pub *pubs, const posting_book_send *send, uint8_t reason);
void posting_book_end_live(posting_book_post *post, bool stays_online);
void posting_book_still_leaving(posting_book_post *posts, const uint8_t post_id[POSTING_BOOK_ID_BYTES]);
void posting_book_note_leaving(posting_book_post *posts, const posting_book_pub *pubs, const posting_book_send *send);
void posting_book_take_offline(posting_book_post *posts, const posting_book_pub *pubs, const uint8_t post_id[POSTING_BOOK_ID_BYTES],
                               uint32_t revision);
void posting_book_note_told_gone(posting_book_post *posts, const uint8_t post_id[POSTING_BOOK_ID_BYTES]);
__attribute__((warn_unused_result)) uint8_t posting_book_sends_picture(const posting_book_post *posts, const uint8_t post_id[POSTING_BOOK_ID_BYTES],
                                                                       uint32_t revision);
__attribute__((warn_unused_result)) uint8_t posting_book_picture_online(const posting_book_post *posts, const posting_book_pub *pubs,
                                                                        const uint8_t old_pub_id[POSTING_BOOK_ID_BYTES],
                                                                        const uint8_t post_id[POSTING_BOOK_ID_BYTES]);

#endif
