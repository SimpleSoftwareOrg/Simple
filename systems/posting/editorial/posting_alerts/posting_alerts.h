#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ALERTS_POSTING_ALERTS_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ALERTS_POSTING_ALERTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/assist/catalog/assist_catalog.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/alert_lines/alert_lines.h"
#include "systems/posting/editorial/alert_words/alert_words.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_groups/posting_groups.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/posting_plans/posting_plans.h"

_Static_assert(POSTING_ALERTS_STATE_BYTES <= EV_MAX_STATE_BYTES, "posting alerts state fits the runtime cap");

extern const ev_module posting_alerts_module;

__attribute__((warn_unused_result)) bool posting_alerts_fold(posting_alerts_state *state, const ev_head *head, const void *payload);
void posting_alerts_put_week(posting_view_buf *buf, const posting_alert_record *record);

#endif
