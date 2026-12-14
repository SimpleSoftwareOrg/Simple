#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_TALLY_SRC_KNOWHOW_TALLY_GLUE_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_TALLY_SRC_KNOWHOW_TALLY_GLUE_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/house/foreign/house_foreign.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/house/knowhow/knowhow_tally/knowhow_tally.h"

void knowhow_tally_saw_on_opened(knowhow_tally_saw *state, const ev_head *head, const notify_opened *event);
void knowhow_tally_saw_on_rejected(knowhow_tally_saw *state, const ev_head *head, const notify_rejected *event);
void knowhow_tally_saw_on_added(knowhow_tally_saw *state, const ev_head *head, const people_added *event);
void knowhow_tally_saw_on_named(knowhow_tally_saw *state, const ev_head *head, const people_named *event);
void knowhow_tally_saw_on_email_set(knowhow_tally_saw *state, const ev_head *head, const people_email_set *event);
void knowhow_tally_saw_on_removed(knowhow_tally_saw *state, const ev_head *head, const people_removed *event);
void knowhow_tally_saw_on_owners_seeded(knowhow_tally_saw *state, const ev_head *head, const people_owners_seeded *event);
void knowhow_tally_saw_on_event_set(knowhow_tally_saw *state, const ev_head *head, const calendar_event_set *event);
void knowhow_tally_saw_on_event_named(knowhow_tally_saw *state, const ev_head *head, const calendar_put_name *event);
void knowhow_tally_saw_on_slugged(knowhow_tally_saw *state, const ev_head *head, const calendar_put_name *event);
void knowhow_tally_saw_on_event_removed(knowhow_tally_saw *state, const ev_head *head, const calendar_drop_event *event);
void knowhow_tally_saw_on_series_set(knowhow_tally_saw *state, const ev_head *head, const calendar_put_series *event);
void knowhow_tally_saw_on_event_series_set(knowhow_tally_saw *state, const ev_head *head, const calendar_put_event_series *event);
void knowhow_tally_saw_on_series_removed(knowhow_tally_saw *state, const ev_head *head, const calendar_drop_series *event);
void knowhow_tally_saw_on_role_set(knowhow_tally_saw *state, const ev_head *head, const staff_role *event);
void knowhow_tally_saw_on_blob_stored(knowhow_tally_saw *state, const ev_head *head, const io_blob_stored *event);

#endif
