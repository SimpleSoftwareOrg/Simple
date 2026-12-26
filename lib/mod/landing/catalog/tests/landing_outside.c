#include "lib/mod/landing/catalog/tests/landing_outside.h"

#include <string.h>

void landing_outside_begin(landing_outside *seen) {
    memset(seen, 0, sizeof *seen);
}

static void see_opened(landing_outside *seen, ev_bytes payload) {
    landing_opened event;
    memcpy(&event, payload.bytes, sizeof event);
    if (event.line != LANDING_LINE_LATEST || seen->opened_count == LANDING_OUTSIDE_OPENED || event.changes > LANDING_STACK_MOST) return;
    landing_outside_opened *opened = &seen->opened[seen->opened_count];
    opened->attempt = event.attempt;
    opened->changes = event.changes;
    memcpy(opened->rows, payload.bytes + sizeof event, event.changes * sizeof opened->rows[0]);
    seen->opened_count++;
}

static void see_landed(landing_outside *seen, ev_bytes payload) {
    landing_landed event;
    memcpy(&event, payload.bytes, sizeof event);
    if (event.landing < LANDING_OUTSIDE_LANDINGS) seen->attempts[event.landing] = event.attempt;
}

static void see_good(landing_outside *seen, ev_bytes payload) {
    landing_good event;
    memcpy(&event, payload.bytes, sizeof event);
    seen->good = event.landing;
    seen->before = event.before;
    seen->doubted = event.state == LANDING_GOOD_DOUBTED;
}

void landing_outside_record(landing_outside *seen, const ev_entry *entry, ev_bytes payload) {
    if (entry == &landing_opened_entry) see_opened(seen, payload);
    if (entry == &landing_landed_entry) see_landed(seen, payload);
    if (entry == &landing_good_entry) see_good(seen, payload);
}

static const landing_outside_opened *opened_of(const landing_outside *seen, uint32_t landing) {
    if (landing >= LANDING_OUTSIDE_LANDINGS || seen->attempts[landing] == 0) return NULL;
    for (uint32_t index = 0; index < seen->opened_count; index++) {
        if (seen->opened[index].attempt == seen->attempts[landing]) return &seen->opened[index];
    }
    return NULL;
}

static bool is_taken_back(const landing_outside *seen, uint32_t landing) {
    for (uint32_t later = landing + 1; later <= seen->good; later++) {
        const landing_outside_opened *opened = opened_of(seen, later);
        for (uint32_t index = 0; opened != NULL && index < opened->changes; index++) {
            if (opened->rows[index].takes_back == landing) return true;
        }
    }
    return false;
}

static void put_change(core_buf_t *into, const landing_opened_row *row) {
    if (core_buf_len(into) != 0) core_buf_put_char(into, ' ');
    core_buf_put_u64(into, row->change);
    core_buf_put_char(into, '.');
    core_buf_put_u64(into, row->version);
}

void landing_outside_landing(const landing_outside *seen, uint32_t landing, core_buf_t *into) {
    const landing_outside_opened *opened = opened_of(seen, landing);
    for (uint32_t index = 0; opened != NULL && index < opened->changes; index++) put_change(into, &opened->rows[index]);
}

void landing_outside_good(const landing_outside *seen, core_buf_t *into) {
    if (seen->before == 0) return;
    for (uint32_t landing = seen->before + 1; landing <= seen->good; landing++) {
        const landing_outside_opened *opened = opened_of(seen, landing);
        if (opened == NULL || is_taken_back(seen, landing)) continue;
        for (uint32_t index = 0; index < opened->changes; index++) {
            if (opened->rows[index].takes_back <= seen->before) put_change(into, &opened->rows[index]);
        }
    }
}
