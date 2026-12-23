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

bool sent_place_of(const sent_place_source *source, const publications_record *record, message_number_service service,
                   message_number_place *dest);
bool sent_place_holds(const sent_place_source *source, const publications_record *record);
bool sent_place_channel_can(const posting_content_state *content, uint8_t channel, uint16_t flag);

#endif
