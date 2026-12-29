#ifndef SYSTEMS_POSTING_EDITORIAL_SWITCH_SOURCE_SWITCH_SOURCE_H
#define SYSTEMS_POSTING_EDITORIAL_SWITCH_SOURCE_SWITCH_SOURCE_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/switch_list/switch_list.h"

typedef struct switch_source_facts {
    const goes_out_facts *goes;
    uint8_t channel;
    uint8_t reserved[7];
} switch_source_facts;

enum { SWITCH_SOURCE_PLACES = POSTING_CONTENT_POSTS_CAP + POSTING_CONTENT_PUBS_CAP };

_Static_assert(sizeof(switch_source_facts) == 16, "switch_source_facts is 16 bytes");

__attribute__((warn_unused_result)) bool switch_source_read(const void *facts, uint32_t place, switch_list_item *out);

#endif
