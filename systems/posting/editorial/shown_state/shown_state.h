#ifndef SYSTEMS_POSTING_EDITORIAL_SHOWN_STATE_SHOWN_STATE_H
#define SYSTEMS_POSTING_EDITORIAL_SHOWN_STATE_SHOWN_STATE_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/shared/posting_content/posting_content.h"

typedef enum shown_state_doubt {
    SHOWN_STATE_DOUBT_POST = 0,
    SHOWN_STATE_DOUBT_CHANGE = 1,
    SHOWN_STATE_DOUBT_DELETION = 2,
    SHOWN_STATE_DOUBT_OLDER = 3
} shown_state_doubt;

typedef struct shown_state_facts {
    const goes_out_facts *goes;
    const posting_content_state *content;
    uint8_t post_state;
    uint8_t channel;
    uint8_t reserved[6];
} shown_state_facts;

__attribute__((warn_unused_result)) goes_out_why shown_state_way_out(const posting_columns_item *item, const shown_state_facts *facts);
__attribute__((warn_unused_result)) bool shown_state_is_change(const posting_columns_item *item, const shown_state_facts *facts);
__attribute__((warn_unused_result)) uint8_t shown_state_of_call(const posting_content_pub *pub, bool is_online);
__attribute__((warn_unused_result)) uint8_t shown_state_of_message(const posting_book_answer *found, const posting_content_state *content,
                                                                   const goes_out_facts *goes);
__attribute__((warn_unused_result)) uint8_t shown_state_left(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                                             const goes_out_facts *goes);
__attribute__((warn_unused_result)) bool shown_state_unwanted_online(const posting_columns_item *item, const shown_state_facts *facts);
__attribute__((warn_unused_result)) bool shown_state_is_taken_back(const posting_columns_item *item, const shown_state_facts *facts);
void shown_state_put_reason(posting_columns_item *item, const shown_state_facts *facts);
__attribute__((warn_unused_result)) bool shown_state_note(posting_columns_item *item, const shown_state_facts *facts);
void shown_state_note_place(posting_columns_place *place, const posting_content_state *content, const goes_out_facts *goes);
__attribute__((warn_unused_result)) shown_state_doubt shown_state_doubt_of(const posting_columns_item *item, const shown_state_facts *facts);
__attribute__((warn_unused_result)) bool shown_state_old_is_online(const posting_columns_item *item, const posting_content_state *content);

#endif
