#ifndef SYSTEMS_POSTING_EDITORIAL_POST_STAND_SRC_POST_STAND_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POST_STAND_SRC_POST_STAND_INTERNAL_H

#include "systems/posting/editorial/post_stand/post_stand.h"

__attribute__((warn_unused_result)) bool post_stand_is_approved(const posts_entry *entry);
__attribute__((warn_unused_result)) bool post_stand_is_cancelled(const posting_content_approval *found);
__attribute__((warn_unused_result)) bool post_stand_may_change(const post_stand_source *source, const publications_record *message);
__attribute__((warn_unused_result)) const publications_record *post_stand_record(const post_stand_source *source, const publications_record *message);
__attribute__((warn_unused_result)) uint8_t post_stand_record_state(const post_stand_source *source, const post_stand *stand,
                                                                    const posting_content_approval *found);
__attribute__((warn_unused_result)) uint8_t post_stand_text(const post_stand_source *source, const publications_record *message,
                                                            const posting_content_approval *found);
__attribute__((warn_unused_result)) uint8_t post_stand_event(const post_stand_source *source, const posting_content_approval *found);

#endif
