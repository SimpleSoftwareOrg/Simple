#ifndef SYSTEMS_OUTSIDE_D1_D1_SEEN_SRC_D1_SEEN_GLUE_H
#define SYSTEMS_OUTSIDE_D1_D1_SEEN_SRC_D1_SEEN_GLUE_H

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/d1/d1_seen/d1_seen.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/sync/catalog/sync_catalog.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"

typedef struct d1_seen_part {
    uint8_t family;
    bool first;
    const uint8_t *ident;
    const void *fixed;
    size_t fixed_bytes;
    ev_bytes tail;
    int64_t time_us;
} d1_seen_part;

enum { D1_SEEN_SLOT_RUN_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0 };

void d1_seen_note(d1_seen_rows *seen, const d1_seen_part *part);
void d1_seen_drop_gap(d1_seen_rows *seen, uint8_t family, const calendar_drop_event_gap *gap, int64_t time_us);
__attribute__((warn_unused_result)) uint32_t d1_seen_above(const d1_seen_rows *seen, uint8_t family, const uint8_t *ident);
__attribute__((warn_unused_result)) uint32_t d1_seen_first_of(const d1_seen_rows *seen, uint8_t family);
void d1_seen_bounds(const d1_seen_rows *seen, const d1_seen_span *span, uint32_t *from, uint32_t *upto);

void d1_seen_rows_on_go(d1_seen_rows *seen, const ev_head *head, const outcall_go *event);
void d1_seen_rows_on_result(d1_seen_rows *seen, const ev_head *head, const outcall_result *event);
void d1_seen_rows_on_put_event(d1_seen_rows *seen, const ev_head *head, const calendar_put_event *event);
void d1_seen_rows_on_put_name(d1_seen_rows *seen, const ev_head *head, const calendar_put_name *event, ev_bytes tail);
void d1_seen_rows_on_put_slug(d1_seen_rows *seen, const ev_head *head, const calendar_put_name *event, ev_bytes tail);
void d1_seen_rows_on_put_event_series(d1_seen_rows *seen, const ev_head *head, const calendar_put_event_series *event);
void d1_seen_rows_on_put_series(d1_seen_rows *seen, const ev_head *head, const calendar_put_series *event, ev_bytes tail);
void d1_seen_rows_on_drop_event_gap(d1_seen_rows *seen, const ev_head *head, const calendar_drop_event_gap *event);
void d1_seen_rows_on_drop_series_gap(d1_seen_rows *seen, const ev_head *head, const calendar_drop_event_gap *event);
void d1_seen_rows_on_put_resv(d1_seen_rows *seen, const ev_head *head, const reservations_core *event, ev_bytes tail);
void d1_seen_rows_on_put_cancelled(d1_seen_rows *seen, const ev_head *head, const reservations_cancelled *event);
void d1_seen_rows_on_resv_set(d1_seen_rows *seen, const ev_head *head, const reservations_core *event, ev_bytes tail);
void d1_seen_rows_on_resv_drop(d1_seen_rows *seen, const ev_head *head, const reservations_removal *event);
void d1_seen_rows_on_resv_removed(d1_seen_rows *seen, const ev_head *head, const reservations_removal *event);
void d1_seen_rows_on_put_content(d1_seen_rows *seen, const ev_head *head, const calendar_put_content *event, ev_bytes tail);
void d1_seen_rows_on_put_tickets(d1_seen_rows *seen, const ev_head *head, const calendar_put_tickets *event, ev_bytes tail);
void d1_seen_rows_on_put_images(d1_seen_rows *seen, const ev_head *head, const calendar_put_images *event, ev_bytes tail);
void d1_seen_rows_on_event_removed(d1_seen_rows *seen, const ev_head *head, const calendar_drop_event *event);
void d1_seen_rows_on_pull_again(d1_seen_rows *seen, const ev_head *head, const d1_pull_again *event);
void d1_seen_rows_on_run_wanted(d1_seen_rows *seen, const ev_head *head, const sync_run_wanted *event);
void d1_seen_rows_on_rt_started(d1_seen_rows *seen, const ev_head *head, const ev_started *event);

#endif
