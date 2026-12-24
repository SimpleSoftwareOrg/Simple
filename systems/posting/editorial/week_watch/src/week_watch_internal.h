#ifndef SYSTEMS_POSTING_EDITORIAL_WEEK_WATCH_SRC_WEEK_WATCH_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_WEEK_WATCH_SRC_WEEK_WATCH_INTERNAL_H

#include "systems/posting/editorial/week_watch/week_watch.h"

bool week_watch_same_id(const uint8_t *left, const uint8_t *right);
bool week_watch_public(const week_watch_event *event);
bool week_watch_in_week(const week_watch_state *state, int64_t week_start_utc, int64_t event_start_utc);
const week_watch_event *week_watch_current(const week_watch_state *state, const uint8_t *event_id);

bool week_watch_was_removed(const week_watch_state *state, const uint8_t *event_id);

bool week_watch_passed(const week_watch_state *state, int64_t week_start_utc, int64_t now_utc);

#endif
