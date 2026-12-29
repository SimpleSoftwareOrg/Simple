#ifndef SYSTEMS_POSTING_EDITORIAL_SENT_PLACE_SENT_PLACE_H
#define SYSTEMS_POSTING_EDITORIAL_SENT_PLACE_SENT_PLACE_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/message_number/message_number.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

typedef struct sent_place_source {
    const posting_content_state *content;
} sent_place_source;

typedef enum sent_place_stand {
    SENT_PLACE_HOLDS = 0,
    SENT_PLACE_MOVED = 1,
    SENT_PLACE_UNKNOWN = 2
} sent_place_stand;

__attribute__((warn_unused_result)) int64_t sent_place_changed_utc(uint8_t stand, const posting_content_approval *found);
__attribute__((warn_unused_result)) const char *sent_place_why(uint8_t stand);
__attribute__((warn_unused_result)) uint8_t sent_place_stands(const sent_place_source *source, const publications_record *record);
__attribute__((warn_unused_result)) bool sent_place_of(const sent_place_source *source, const publications_record *record, message_number_service service,
                                                       message_number_place *dest);
__attribute__((warn_unused_result)) bool sent_place_holds(const sent_place_source *source, const publications_record *record);
__attribute__((warn_unused_result)) bool sent_place_channel_can(const posting_content_state *content, uint8_t channel, uint16_t flag);

#endif
