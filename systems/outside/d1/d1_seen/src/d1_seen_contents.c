#include <string.h>

#include "systems/outside/d1/d1_seen/src/d1_seen_glue.h"

static uint32_t count_of(const d1_seen_rows *seen) {
    return seen->content_count < D1_SEEN_CONTENTS ? seen->content_count : D1_SEEN_CONTENTS;
}

static uint32_t place_of(const d1_seen_rows *seen, const uint8_t *ident) {
    uint32_t count = count_of(seen);
    uint32_t place = 0;
    while (place < count && memcmp(seen->contents[place].ident, ident, D1_ID_BYTES) != 0) place++;
    return place;
}

static d1_seen_content *row_for(d1_seen_rows *seen, const uint8_t *ident) {
    uint32_t count = count_of(seen);
    uint32_t place = place_of(seen, ident);
    d1_seen_content *row;
    if (place >= D1_SEEN_CONTENTS) return NULL;
    row = &seen->contents[place];
    if (place < count) return row;
    memset(row, 0, sizeof *row);
    memcpy(row->ident, ident, D1_ID_BYTES);
    seen->content_count = count + 1u;
    return row;
}

static void forget(d1_seen_rows *seen, const uint8_t *ident) {
    uint32_t count = count_of(seen);
    uint32_t place = place_of(seen, ident);
    if (place >= count) return;
    seen->contents[place] = seen->contents[count - 1u];
    memset(&seen->contents[count - 1u], 0, sizeof seen->contents[0]);
    seen->content_count = count - 1u;
}

static uint64_t digest_of(const void *fixed, size_t fixed_bytes, ev_bytes tail) {
    return d1_seen_mix(d1_seen_mix(d1_seen_start, fixed, fixed_bytes), tail.bytes, tail.len);
}

static void note(d1_seen_rows *seen, const d1_seen_content_put *put) {
    d1_seen_content *row = row_for(seen, put->ident);
    if (row != NULL) row->digest[put->part] = put->digest;
}

void d1_seen_rows_on_put_content(d1_seen_rows *seen, const ev_head *head, const calendar_put_content *event, ev_bytes tail) {
    d1_seen_content_put put = {event->event_id, digest_of(event, sizeof *event, tail), D1_SEEN_TEXTS};
    (void)head;
    note(seen, &put);
}

void d1_seen_rows_on_put_tickets(d1_seen_rows *seen, const ev_head *head, const calendar_put_tickets *event, ev_bytes tail) {
    d1_seen_content_put put = {event->event_id, digest_of(event, sizeof *event, tail), D1_SEEN_TICKETS};
    (void)head;
    note(seen, &put);
}

void d1_seen_rows_on_put_images(d1_seen_rows *seen, const ev_head *head, const calendar_put_images *event, ev_bytes tail) {
    d1_seen_content_put put = {event->event_id, digest_of(event, sizeof *event, tail), D1_SEEN_IMAGES};
    (void)head;
    note(seen, &put);
}

void d1_seen_rows_on_event_removed(d1_seen_rows *seen, const ev_head *head, const calendar_drop_event *event) {
    (void)head;
    forget(seen, event->event_id);
    seen->full_at_us[D1_SEEN_CONTENT] = 0;
}

bool d1_seen_content_same(const d1_seen_rows *seen, const d1_seen_content_put *put) {
    uint32_t place;
    if (seen == NULL || seen->full[D1_SEEN_CONTENT] != 0 || put->part >= D1_SEEN_CONTENT_PARTS) return false;
    place = place_of(seen, put->ident);
    return place < count_of(seen) && seen->contents[place].digest[put->part] == put->digest;
}
