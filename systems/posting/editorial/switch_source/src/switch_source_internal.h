#ifndef SYSTEMS_POSTING_EDITORIAL_SWITCH_SOURCE_SRC_SWITCH_SOURCE_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_SWITCH_SOURCE_SRC_SWITCH_SOURCE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/posting_book/posting_book.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/switch_list/switch_list.h"
#include "systems/posting/editorial/switch_source/switch_source.h"

typedef struct switch_source_thing {
    const switch_source_facts *source;
    const posting_book_post *post;
    const uint8_t *post_id;
    const uint8_t *pub_id;
    int64_t due_utc;
    uint64_t order;
    uint32_t revision;
    uint8_t kind;
    uint8_t is_under_way;
    uint8_t reserved[2];
} switch_source_thing;

__attribute__((warn_unused_result)) bool switch_source_pub_row(const switch_source_facts *source, uint32_t slot, switch_list_item *out);
__attribute__((warn_unused_result)) bool switch_source_post_row(const switch_source_facts *source, uint32_t slot, switch_list_item *out);
__attribute__((warn_unused_result)) bool switch_source_thing_finish(const switch_source_thing *thing, switch_list_item *out);
__attribute__((warn_unused_result)) bool switch_source_event_begun(const posting_content_state *content, const posting_book_post *post, int64_t now_utc);
__attribute__((warn_unused_result)) bool switch_source_is_quiet(const switch_source_thing *thing);
__attribute__((warn_unused_result)) uint64_t switch_source_place_sum(const switch_source_thing *thing);

#endif
