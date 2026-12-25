#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/relline/relline.h"
#include "lib/ds/relline/src/relline_internal.h"

typedef struct asked {
    const relline_order *order;
    const relline_release *base;
    uint32_t app_bit;
} asked;

static const relline_digest g_no_digest = {.bytes = {0}};

static bool is_digest(const relline_digest *digest) {
    return memcmp(digest, &g_no_digest, sizeof *digest) != 0;
}

static uint32_t least_place(const relline_release *base) {
    return base != NULL ? base->version : 1u;
}

static bool is_taken(const asked *cut, uint32_t index) {
    const relline_landed *landed = &cut->order->landed[index];
    bool repair = cut->order->repair != 0;
    bool wanted = repair ? landed->change.number == cut->order->repair : landed->change.version <= cut->order->version;
    return wanted && (landed->apps & cut->app_bit) != 0 && !relline_holds(cut->base, &landed->change);
}

static bool is_twice(const asked *cut, uint32_t index) {
    uint32_t number = cut->order->landed[index].change.number;
    for (uint32_t other = 0; other < index; other++) {
        if (cut->order->landed[other].change.number == number && is_taken(cut, other)) return true;
    }
    return false;
}

static relline_rc check_place(const relline *line, const asked *cut) {
    bool first = line->newest == 0 && cut->order->from == 0 && cut->order->repair == 0;
    if (line->kept == RELLINE_RELEASES || line->newest == UINT32_MAX) return RELLINE_RELEASES_FULL;
    if (cut->base == NULL && !first) return RELLINE_NO_SUCH_RELEASE;
    if (cut->order->repair == 0) return cut->order->version < least_place(cut->base) ? RELLINE_OLDER_PLACE : RELLINE_DONE;
    return cut->base->repair_count == RELLINE_REPAIRS ? RELLINE_REPAIRS_FULL : RELLINE_DONE;
}

static relline_rc check_digests(const relline_order *order) {
    if (order->system_count > RELLINE_SYSTEMS) return RELLINE_SYSTEMS_FULL;
    if (!is_digest(&order->program)) return RELLINE_NO_DIGEST;
    for (uint32_t index = 0; index < order->system_count; index++) {
        if (!is_digest(&order->systems[index].digest)) return RELLINE_NO_DIGEST;
    }
    return RELLINE_DONE;
}

static relline_rc check_landed(const relline_order *order) {
    for (uint32_t index = 0; index < order->landed_count; index++) {
        const relline_landed *landed = &order->landed[index];
        if (landed->change.number == 0 || landed->change.version == 0 || landed->apps > RELLINE_ALL_APPS) return RELLINE_BAD_ROW;
    }
    return RELLINE_DONE;
}

static relline_rc check_taken(const asked *cut) {
    uint32_t taken = 0;
    for (uint32_t index = 0; index < cut->order->landed_count; index++) {
        if (!is_taken(cut, index)) continue;
        if (taken == RELLINE_CHANGES) return RELLINE_CHANGES_FULL;
        if (is_twice(cut, index)) return RELLINE_TWICE;
        taken++;
    }
    return cut->order->repair != 0 && taken == 0 ? RELLINE_NO_REPAIR : RELLINE_DONE;
}

static relline_rc check(const relline *line, const asked *cut) {
    relline_rc rc = check_place(line, cut);
    if (rc == RELLINE_DONE) rc = check_digests(cut->order);
    if (rc == RELLINE_DONE) rc = check_landed(cut->order);
    return rc == RELLINE_DONE ? check_taken(cut) : rc;
}

static void write_head(const asked *cut, uint32_t number, relline_release *release) {
    const relline_order *order = cut->order;
    memset(release, 0, sizeof *release);
    release->number = number;
    release->from = order->from;
    release->program = order->program;
    release->version = order->repair != 0 ? cut->base->version : order->version;
    release->system_count = order->system_count;
    for (uint32_t index = 0; index < order->system_count; index++) release->systems[index] = order->systems[index];
}

static void write_changes(const asked *cut, relline_release *release) {
    for (uint32_t index = 0; index < cut->order->landed_count; index++) {
        const relline_change *change = &cut->order->landed[index].change;
        if (!is_taken(cut, index)) continue;
        release->changes[release->change_count] = *change;
        release->change_count++;
        if (change->approval == 0) release->unapproved++;
    }
}

static void write_repairs(const asked *cut, relline_release *release) {
    uint32_t count = cut->base != NULL ? cut->base->repair_count : 0u;
    for (uint32_t index = 0; index < count; index++) {
        const relline_change *repair = &cut->base->repairs[index];
        if (repair->version <= release->version) continue;
        release->repairs[release->repair_count] = *repair;
        release->repair_count++;
    }
    if (cut->order->repair == 0) return;
    release->repairs[release->repair_count] = release->changes[0];
    release->repair_count++;
}

relline_answer relline_cut(relline *line, const relline_order *order) {
    asked cut = {.order = order, .base = relline_find(line, order->from), .app_bit = UINT32_C(1) << line->app};
    relline_rc rc = check(line, &cut);
    uint32_t number = line->newest + 1u;
    relline_release *release = &line->releases[number % RELLINE_RELEASES];
    if (rc != RELLINE_DONE) return (relline_answer){.rc = rc};
    write_head(&cut, number, release);
    write_changes(&cut, release);
    write_repairs(&cut, release);
    line->newest = number;
    line->kept++;
    return (relline_answer){.rc = rc, .number = number, .unapproved = release->unapproved, .complete = release->unapproved == 0};
}
