#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_OUT_POSTING_OUT_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_OUT_POSTING_OUT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct posting_content_busy {
    uint32_t scheduled;
    uint32_t under_way;
    uint32_t live;
    uint8_t first_post[EDITORIAL_ID_BYTES];
} posting_content_busy;

typedef enum posting_out_own {
    POSTING_OUT_OWN_NONE = 0,
    POSTING_OUT_OWN_OPEN = 1,
    POSTING_OUT_OWN_UNSENT = 2,
    POSTING_OUT_OWN_WENT = 3,
    POSTING_OUT_OWN_LIVE = 4
} posting_out_own;

typedef enum posting_out_pack {
    POSTING_OUT_PACK_FREE = 0,
    POSTING_OUT_PACK_OLDER = 1,
    POSTING_OUT_PACK_HELD = 2
} posting_out_pack;

typedef struct posting_out_text {
    const uint8_t *old_pub_id;
    posting_book_out out;
    posting_out_own own;
    uint8_t state;
    uint8_t is_unwanted;
    uint8_t is_change;
    uint8_t is_held;
    uint8_t has_room;
    uint8_t is_place_away;
    uint8_t can_edit;
    uint8_t can_delete;
    uint8_t is_by_person;
    uint8_t is_older_pack;
    uint8_t is_turned_away;
    uint8_t reserved[5];
} posting_out_text;

typedef struct posting_out_first {
    uint16_t route_id;
    uint8_t channel;
    uint8_t has_place;
    uint8_t has_address;
    uint8_t reserved[3];
} posting_out_first;

__attribute__((warn_unused_result)) posting_content_busy posting_content_busy_of(const posting_content_state *state, uint8_t channel);
__attribute__((warn_unused_result)) bool posting_content_goes_nowhere(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_content_would_go_nowhere(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_content_change_has_no_place(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                             uint16_t *route_id);
__attribute__((warn_unused_result)) bool posting_content_has_no_place(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                      uint16_t *route_id);
__attribute__((warn_unused_result)) bool posting_out_gets_its_place(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                    const posting_out_first *first);
__attribute__((warn_unused_result)) bool posting_content_waits_for_its_place(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_out_is_held_back(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                                  uint32_t near_slot);
__attribute__((warn_unused_result)) bool posting_out_is_online(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_out_is_handed(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_out_way_is_free(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_out_has_open_pack(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) posting_out_pack posting_out_pack_of(const posting_content_state *state, const uint8_t pub_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) bool posting_out_may_drop_text(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);
__attribute__((warn_unused_result)) posting_out_text posting_out_text_of(const posting_content_state *state, const uint8_t post_id[EDITORIAL_ID_BYTES]);

#endif
