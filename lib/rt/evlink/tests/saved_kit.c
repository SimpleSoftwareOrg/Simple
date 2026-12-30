#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evlink/tests/link_kit.h"
#include "lib/rt/evlink/tests/saved_kit.h"

static _Alignas(8) unsigned char g_windows[EV_MAX_SYSTEMS * (uint32_t)KIT_WINDOW_BYTES];
static _Alignas(8) unsigned char g_scan_window[KIT_WINDOW_BYTES];

bool evlink_saved_fresh(evlink *links, const evplan *plan, const rawfile *file) {
    evlink_args args = {plan, file, g_windows, KIT_WINDOW_BYTES, false, NULL, 0};
    return evlink_init(links, &args);
}

bool evlink_saved_apply(evlink *links, uint64_t from, uint64_t until) {
    rawfile_cursor cursor;
    rawfile_record record;
    if (!rawfile_cursor_init(&cursor, g_scan_window, sizeof g_scan_window, from)) return false;
    for (;;) {
        rawfile_rc result = rawfile_next(links->args.file, &cursor, &record);
        if (result == RAWFILE_END) return true;
        if (result != RAWFILE_OK) return false;
        if (record.group >= until) return true;
        if (evlink_apply(links, &record) != EVLINK_OK) return false;
    }
}

static bool same_head(const evlink *left, const evlink *right) {
    if (left->starts != right->starts || left->import_end != right->import_end) return false;
    if (left->opened_at != right->opened_at || left->last_step_group != right->last_step_group) return false;
    if (left->import_state != right->import_state || left->opened != right->opened) return false;
    if (left->stepped_since_open != right->stepped_since_open) return false;
    return left->listed == right->listed && left->build_routes == right->build_routes && left->unsafe == right->unsafe;
}

static bool same_notes(const evlink *left, const evlink *right) {
    if (left->noted_end != right->noted_end) return false;
    for (uint16_t index = 0; index < EV_MAX_SYSTEMS; index++) {
        const evlink_target *one = &left->targets[index];
        const evlink_target *two = &right->targets[index];
        if (one->first != two->first || one->last != two->last) return false;
    }
    return true;
}

static bool same_routes(const evlink *left, const evlink *right) {
    uint16_t index;
    if (left->route_count != right->route_count) return false;
    for (index = 0; index < left->route_count; index++) {
        const evlink_route *one = &left->routes[index];
        const evlink_route *two = &right->routes[index];
        if (one->from != two->from || one->from_kind != two->from_kind) return false;
        if (one->into != two->into || one->into_kind != two->into_kind) return false;
        if (one->since != two->since || one->known != two->known || one->carried != two->carried) return false;
    }
    return true;
}

static bool same_outlets(const evlink_outlets *left, const evlink_outlets *right) {
    uint16_t index;
    if (left->count != right->count) return false;
    for (index = 0; index < left->count; index++) {
        if (left->kinds[index] != right->kinds[index]) return false;
    }
    return true;
}

static bool same_targets_and_outlets(const evlink *left, const evlink *right) {
    uint16_t index;
    for (index = 0; index < EV_MAX_SYSTEMS; index++) {
        if (left->targets[index].known != right->targets[index].known) return false;
        if (left->targets[index].next != right->targets[index].next) return false;
        if (left->targets[index].listed_at != right->targets[index].listed_at) return false;
        if (!same_outlets(&left->latest[index], &right->latest[index])) return false;
        if (!same_outlets(&left->prior[index], &right->prior[index])) return false;
    }
    return true;
}

static bool same_ahead_and_future(const evlink *left, const evlink *right) {
    uint16_t index;
    if (left->ahead_count != right->ahead_count) return false;
    for (index = 0; index < left->ahead_count; index++) {
        const evlink_ahead *one = &left->ahead[index];
        const evlink_ahead *two = &right->ahead[index];
        if (one->system != two->system || one->scope != two->scope || one->count != two->count) return false;
        if (memcmp(one->head, two->head, EVLINK_HEAD_BYTES) != 0) return false;
    }
    if (left->future.count != right->future.count || left->future.bytes != right->future.bytes) return false;
    return left->future.bytes == 0 || memcmp(left->future.records, right->future.records, left->future.bytes) == 0;
}

bool evlink_saved_same(const evlink *left, const evlink *right) {
    if (left == NULL || right == NULL) return false;
    if (!same_head(left, right) || !same_routes(left, right) || !same_notes(left, right)) return false;
    return same_targets_and_outlets(left, right) && same_ahead_and_future(left, right);
}

uint32_t evlink_saved_pending(evlink *links, evlink_saved_next *list, uint32_t cap) {
    uint32_t count = 0;
    uint16_t total = evplan_system_count(links->args.plan);
    uint16_t target;
    for (target = 0; target < total; target++) {
        evlink_delivery delivery;
        while (evlink_peek(links, target, &delivery) == EVLINK_OK) {
            if (count < cap) list[count] = (evlink_saved_next){target, delivery.kind, delivery.record.offset};
            count++;
            evlink_take(links, target);
        }
    }
    return count;
}
