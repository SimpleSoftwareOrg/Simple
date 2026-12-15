#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_SEEN_SRC_ICASH_SEEN_GLUE_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_SEEN_SRC_ICASH_SEEN_GLUE_H

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/foreign/outside_foreign.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/icash_seen/icash_seen.h"
#include "systems/outside/sync/catalog/sync_catalog.h"

enum { ICASH_SEEN_SLOT_RUN_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0 };

void icash_seen_rows_on_go(icash_seen_rows *seen, const ev_head *head, const outcall_go *event);
void icash_seen_rows_on_pull_again(icash_seen_rows *seen, const ev_head *head, const icash_pull_again *event);
void icash_seen_rows_on_put_item(icash_seen_rows *seen, const ev_head *head, const pos_put_item *event);
void icash_seen_rows_on_put_item_name(icash_seen_rows *seen, const ev_head *head, const pos_put_name *event);
void icash_seen_rows_on_pull_complete(icash_seen_rows *seen, const ev_head *head, const pos_pull_complete *event);
void icash_seen_rows_on_result(icash_seen_rows *seen, const ev_head *head, const outcall_result *event);
void icash_seen_rows_on_put_group(icash_seen_rows *seen, const ev_head *head, const pos_group *event);
void icash_seen_rows_on_group_name(icash_seen_rows *seen, const ev_head *head, const pos_group *event);
void icash_seen_rows_on_category(icash_seen_rows *seen, const ev_head *head, const pos_put_category *event);
void icash_seen_rows_on_groups_end(icash_seen_rows *seen, const ev_head *head, const pos_categories_complete *event);
void icash_seen_rows_on_run_wanted(icash_seen_rows *seen, const ev_head *head, const sync_run_wanted *event);
void icash_seen_rows_on_item_set(icash_seen_rows *seen, const ev_head *head, const pos_item_set *event);
void icash_seen_rows_on_applied(icash_seen_rows *seen, const ev_head *head, const pos_change_applied *event);
void icash_seen_rows_on_rt_started(icash_seen_rows *seen, const ev_head *head, const ev_started *event);

#endif
