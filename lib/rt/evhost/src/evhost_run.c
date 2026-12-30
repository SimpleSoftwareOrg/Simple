#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/src/evhost_internal.h"

typedef enum { LINK_EMPTY = 0, LINK_READY, LINK_LATER } link_answer;

static evhost_rc link_state(evhost *host, uint16_t system, evlink_delivery *delivery, link_answer *answer) {
    evlink_rc result = evlink_peek_within(&host->links, system, &host->search, delivery);
    *answer = result == EVLINK_OK ? LINK_READY : LINK_EMPTY;
    if (result == EVLINK_LATER) *answer = LINK_LATER;
    if (result == EVLINK_OK || result == EVLINK_END || result == EVLINK_LATER) return EVHOST_OK;
    return result == EVLINK_CORRUPT ? EVHOST_CORRUPT : EVHOST_IO;
}

static evhost_rc inbox_step(evhost_group *group, uint16_t system) {
    evhost *host = group->host;
    evinbox *inbox = &host->inboxes[system];
    evinbox_entry entry;
    evstep_input input = {.system = system, .stored = false, .origin = NULL};
    evhost_rc result;
    if (!evinbox_peek(inbox, &entry)) return EVHOST_DAMAGED;
    input.head = (ev_head){.len = entry.len, .kind = entry.kind, .reserved = 0, .seq = host->next_seq[system],
                           .cause = 0, .time_us = evhost_wall_stamp(host)};
    input.payload = entry.payload;
    result = evhost_group_step(group, &input, EVHOST_DAMAGED);
    if (result != EVHOST_OK) return result;
    evinbox_take(inbox);
    return EVHOST_OK;
}

static evhost_rc held_step(evhost_group *group, uint16_t system) {
    evhost *host = group->host;
    evhost_waits *waits = &host->waits[system];
    evstep_input input = {.system = system, .stored = false, .origin = NULL, .payload = waits->bytes};
    evhost_rc result;
    input.head = (ev_head){.len = waits->len, .kind = waits->kind, .reserved = 0, .seq = host->next_seq[system],
                           .cause = 0, .time_us = evhost_wall_stamp(host)};
    result = evhost_group_step(group, &input, EVHOST_DAMAGED);
    if (result != EVHOST_OK) return result;
    waits->held = false;
    host->inboxes[system].inbox_next = false;
    return EVHOST_OK;
}

static evhost_rc link_step(evhost_group *group, uint16_t system, const evlink_delivery *delivery) {
    evhost *host = group->host;
    const rawfile_record *record = &delivery->record;
    rawfile_origin origin = {.system = record->system, .seq = record->head.seq, .offset = record->offset};
    evstep_input input = {.system = system, .stored = true, .origin = &origin, .payload = record->payload};
    evhost_rc result;
    input.head = (ev_head){.len = record->head.len, .kind = delivery->kind, .reserved = 0,
                           .seq = host->next_seq[system], .cause = 0, .time_us = record->head.time_us};
    result = evhost_group_step(group, &input, EVHOST_CORRUPT);
    if (result != EVHOST_OK) return result;
    evlink_take(&host->links, system);
    evinbox_link_taken(&host->inboxes[system]);
    return EVHOST_OK;
}

static uint16_t queue_kind(const evhost *host, uint16_t system) {
    evinbox_entry entry;
    if (host->waits[system].held) return host->waits[system].kind;
    return evinbox_peek(&host->inboxes[system], &entry) ? entry.kind : EV_NO_KIND;
}

static bool queue_first(const evhost *host, uint16_t system, bool link_ready) {
    if (host->waits[system].held) return !link_ready || host->inboxes[system].inbox_next;
    return evinbox_first(&host->inboxes[system], link_ready);
}

static evhost_rc queue_step(evhost_group *group, uint16_t system) {
    if (group->host->waits[system].held) return held_step(group, system);
    return inbox_step(group, system);
}

static bool inbox_ready(const evhost_group *group, uint16_t system) {
    const evhost *host = group->host;
    return evinbox_count(&host->inboxes[system]) > 0 || evhost_wait_ready(host, system, group->late);
}

static evhost_rc take_ready(evhost_group *group, uint16_t system, const evlink_delivery *routed, bool *took) {
    evhost *host = group->host;
    bool link_ready = routed != NULL;
    bool inbox_now;
    bool from_inbox;
    if (!evinbox_sound(&host->inboxes[system])) return EVHOST_DAMAGED;
    inbox_now = inbox_ready(group, system);
    if (!link_ready && !inbox_now) return EVHOST_OK;
    from_inbox = inbox_now && queue_first(host, system, link_ready);
    group->full = !evhost_group_fits(group, system, from_inbox ? queue_kind(host, system) : routed->kind, !from_inbox);
    if (group->full) return EVHOST_OK;
    *took = true;
    return from_inbox ? queue_step(group, system) : link_step(group, system, routed);
}

static evhost_rc take_turn(evhost_group *group, uint16_t system, bool *took) {
    evlink_delivery delivery;
    link_answer answer = LINK_EMPTY;
    evhost_rc result = link_state(group->host, system, &delivery, &answer);
    *took = false;
    if (result != EVHOST_OK) return result;
    if (answer != LINK_LATER) return take_ready(group, system, answer == LINK_READY ? &delivery : NULL, took);
    group->full = true;
    group->host->searching = true;
    return EVHOST_OK;
}

static bool group_open(const evhost_group *group, uint16_t idle, uint16_t count) {
    if (group->full || idle >= count || group->refused_system != EVHOST_NONE) return false;
    return group->steps < group->host->config.group_steps;
}

static evhost_rc fill_pass(evhost_group *group) {
    evhost *host = group->host;
    uint16_t count = evplan_system_count(&host->plan);
    uint16_t system = host->last_system >= count ? 0 : ((host->last_system + 1u) % count);
    uint16_t idle = 0;
    while (group_open(group, idle, count)) {
        bool took = false;
        evhost_rc result = take_turn(group, system, &took);
        if (result != EVHOST_OK) return result;
        if (took) host->last_system = system;
        idle = took ? 0 : (uint16_t)(idle + 1u);
        system = (system + 1u) % count;
    }
    return EVHOST_OK;
}

static evhost_rc fill_group(evhost_group *group) {
    evhost_rc result = fill_pass(group);
    if (result != EVHOST_OK || !group_open(group, 0, 1) || !evhost_inbox_left(group->host)) return result;
    group->late = true;
    return fill_pass(group);
}

static evhost_rc any_ready(evhost *host, bool *ready) {
    uint16_t count = evplan_system_count(&host->plan);
    for (uint16_t system = 0; system < count && !*ready; system++) {
        if (!evinbox_sound(&host->inboxes[system])) return EVHOST_DAMAGED;
        *ready = evinbox_count(&host->inboxes[system]) > 0 || evhost_wait_ready(host, system, false);
    }
    return EVHOST_OK;
}

static evhost_rc search_links(evhost *host, bool *ready, bool *later) {
    uint16_t count = evplan_system_count(&host->plan);
    for (uint16_t system = 0; system < count; system++) {
        evlink_delivery delivery;
        link_answer answer = LINK_EMPTY;
        evhost_rc result = link_state(host, system, &delivery, &answer);
        if (result != EVHOST_OK) return result;
        *ready = *ready || answer == LINK_READY;
        *later = *later || answer == LINK_LATER;
    }
    return EVHOST_OK;
}

evhost_rc evhost_read_space(evhost *host) {
    const ports_kfs_t *files = &host->config.files;
    uint64_t free_bytes = 0;
    if (files->ops->free_bytes(files->ctx, &free_bytes) != PORTS_KFS_OK) return EVHOST_IO;
    host->free_bytes = free_bytes;
    return EVHOST_OK;
}

static void report_ran(const evhost_group *group, evhost_ran *ran) {
    if (ran == NULL) return;
    ran->steps = group->steps;
    ran->records = group->records;
    ran->bytes = group->area.used;
    ran->refused = group->refused;
    ran->outlets = group->outlets;
}

static evhost_rc run_group(evhost *host, evhost_ran *ran) {
    evhost_group group;
    evhost_rc result;
    evhost_group_start(&group, host);
    result = fill_group(&group);
    if (result != EVHOST_OK) {
        report_ran(&group, ran);
        return evhost_fail(host, result);
    }
    if (group.steps == 0) return EVHOST_IDLE;
    result = evhost_group_finish(&group);
    report_ran(&group, ran);
    return result;
}

static evhost_rc find_ready(evhost *host, bool *ready, bool *later) {
    evhost_rc result = evhost_read_space(host);
    if (result == EVHOST_OK) result = search_links(host, ready, later);
    if (result == EVHOST_OK) result = any_ready(host, ready);
    if (result != EVHOST_OK) return result;
    host->searching = *later;
    if (*later) return EVHOST_OK;
    if (host->config.wait_kind_count > 0 && evhost_waits_due(host)) *ready = true;
    return EVHOST_OK;
}

static void allow_search(evhost *host, uint64_t cost, uint64_t times) {
    uint64_t left = cost > UINT64_MAX / times ? UINT64_MAX : cost * times;
    host->search = (evlink_allowance){.left = left, .record_cost = EVHOST_FOLD_RECORD_COST, .byte_cost = EVHOST_FOLD_BYTE_COST};
}

static evhost_rc may_run(evhost *host) {
    if (host == NULL) return EVHOST_ARG;
    if (!host->open) return EVHOST_NOT_OPEN;
    if (host->sealed) return evhost_refuse_late(host);
    return host->delivering || host->starting ? EVHOST_ARG : EVHOST_OK;
}

evhost_rc evhost_run_within(evhost *host, evhost_ran *ran, uint64_t search_cost) {
    bool ready = false;
    bool later = false;
    evhost_rc result = may_run(host);
    if (ran != NULL) memset(ran, 0, sizeof *ran);
    if (result != EVHOST_OK) return result;
    allow_search(host, search_cost, 1);
    result = find_ready(host, &ready, &later);
    if (result != EVHOST_OK) return evhost_fail(host, result);
    if (later) return EVHOST_OK;
    if (!ready) return EVHOST_IDLE;
    if (host->free_bytes < host->step_mark) return EVHOST_LOW_SPACE;
    allow_search(host, search_cost, EVHOST_GROUP_SEARCH);
    return run_group(host, ran);
}

evhost_rc evhost_run(evhost *host, evhost_ran *ran) {
    return evhost_run_within(host, ran, EVHOST_TURN_COST);
}

void evhost_flush(evhost *host) {
    uint32_t groups = 0;
    if (!host->open || host->starting || !evhost_inbox_left(host)) return;
    host->flushing = true;
    while (groups < EVHOST_FLUSH_GROUPS && evhost_run_within(host, NULL, UINT64_MAX) == EVHOST_OK) groups++;
    host->flushing = false;
}

evhost_rc evhost_open_space(evhost *host, evhost_report *report) {
    evhost_rc result = evhost_read_space(host);
    report->free_bytes = host->free_bytes;
    return result;
}
