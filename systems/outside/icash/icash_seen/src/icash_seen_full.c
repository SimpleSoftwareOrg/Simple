#include <string.h>

#include "systems/outside/icash/icash_seen/src/icash_seen_glue.h"

static const int64_t us_per_s = 1000000;

static bool full_due(int64_t full_at_us, int64_t now_us) {
    if (full_at_us <= 0 || now_us < full_at_us) return true;
    return now_us - full_at_us >= ICASH_SEEN_FULL_EVERY_S * us_per_s;
}

static void list_all_again(icash_seen_rows *seen) {
    seen->full_at_us = 0;
    seen->groups_full_at_us = 0;
}

static void listing_starts(icash_seen_rows *seen, uint16_t operation, int64_t now_us) {
    if (operation == ICASH_OP_GROUPS) {
        seen->groups_full = full_due(seen->groups_full_at_us, now_us);
        return;
    }
    seen->full = seen->overflow != 0 || full_due(seen->full_at_us, now_us);
    if (seen->full != 0) seen->overflow = 0;
}

void icash_seen_rows_on_go(icash_seen_rows *seen, const ev_head *head, const outcall_go *event) {
    icash_arg arg;
    if (event->operation != ICASH_OP_ITEMS && event->operation != ICASH_OP_GROUPS) return;
    memcpy(&arg, event->arg, sizeof arg);
    seen->page_go = head->seq;
    seen->page_operation = event->operation;
    seen->page_opens = arg.prev_id == 0;
    if (seen->page_opens != 0) listing_starts(seen, event->operation, head->time_us);
}

static void new_readers(icash_seen_rows *seen, uint8_t readers) {
    bool opens_groups = seen->page_opens != 0 && seen->page_operation == ICASH_OP_GROUPS;
    bool opens_items = seen->page_opens != 0 && seen->page_operation == ICASH_OP_ITEMS;
    seen->readers = readers;
    if (!opens_items || seen->full == 0) seen->full_at_us = 0;
    if (!opens_groups || seen->groups_full == 0) seen->groups_full_at_us = 0;
}

void icash_seen_rows_on_result(icash_seen_rows *seen, const ev_head *head, const outcall_result *event) {
    icash_done done;
    (void)head;
    if (seen->page_go == 0 || event->go_seq != seen->page_go) return;
    seen->page_go = 0;
    memcpy(&done, event->done_arg, sizeof done);
    if (event->outcome == OUTCALL_OUTCOME_OK && done.readers != seen->readers) new_readers(seen, done.readers);
}

void icash_seen_rows_on_run_wanted(icash_seen_rows *seen, const ev_head *head, const sync_run_wanted *event) {
    (void)head;
    if (event->adapter == SYNC_ADAPTER_ICASH) list_all_again(seen);
}

void icash_seen_rows_on_pull_again(icash_seen_rows *seen, const ev_head *head, const icash_pull_again *event) {
    uint8_t readers = seen->readers;
    (void)head;
    (void)event;
    memset(seen, 0, sizeof *seen);
    seen->readers = readers;
}

void icash_seen_rows_on_rt_started(icash_seen_rows *seen, const ev_head *head, const ev_started *event) {
    (void)seen;
    (void)head;
    (void)event;
}
