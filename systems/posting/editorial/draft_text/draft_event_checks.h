#ifndef SYSTEMS_POSTING_EDITORIAL_DRAFT_TEXT_DRAFT_EVENT_CHECKS_H
#define SYSTEMS_POSTING_EDITORIAL_DRAFT_TEXT_DRAFT_EVENT_CHECKS_H

#include <stdbool.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

__attribute__((warn_unused_result)) bool drafting_valid_drafted(const editorial_post_drafted *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool drafting_valid_stale(const editorial_post_stale *event);
__attribute__((warn_unused_result)) bool drafting_valid_scheduled(const editorial_post_scheduled *event);
__attribute__((warn_unused_result)) bool drafting_valid_rejected(const editorial_post_rejected *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool drafting_valid_withdrawn(const editorial_post_withdrawn *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool drafting_valid_due(const editorial_pub_due *event);
__attribute__((warn_unused_result)) bool drafting_valid_live(const editorial_pub_live *event, ev_bytes tail);
__attribute__((warn_unused_result)) bool drafting_valid_route_event(const editorial_route_set *event);
__attribute__((warn_unused_result)) bool drafting_valid_channel_event(const editorial_channel_set *event, ev_bytes tail);

#endif
