#ifndef SYSTEMS_POSTING_EDITORIAL_ALERT_LINES_ALERT_LINES_H
#define SYSTEMS_POSTING_EDITORIAL_ALERT_LINES_ALERT_LINES_H

#include <stdbool.h>

#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

__attribute__((warn_unused_result)) bool posting_alerts_has_post(const posting_alert_record *record);
void posting_alerts_put_reason(posting_view_buf *buf, const posting_alert_record *record);
void posting_alerts_put_times(posting_view_buf *buf, const posting_alert_record *record);
void posting_alerts_put_halted_deletion(posting_view_buf *buf, const posting_alert_record *record);
void posting_alerts_put_action(posting_view_buf *buf, const posting_alerts_state *state, const posting_alert_record *record);
void posting_alerts_put_place(posting_view_buf *buf, const posting_alert_record *record, const uint8_t *event_id);
enum { POSTING_ALERT_NEED_BYTES = 384 };

void posting_alerts_put_need(posting_view_buf *buf, const posting_alert_record *record, const uint8_t *event_id);

#endif
