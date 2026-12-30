#include <string.h>

#include "lib/mod/relbook/catalog/src/relbook_inner.h"

static bool can_be_kept(const relbook_book *book, const release_found_live *event, ev_bytes tail) {
    if (tail.bytes == NULL || event->name_bytes == 0u || event->name_bytes > RELEASE_NAME_MOST) return false;
    if (event->project == 0u || event->name_bytes != tail.len || relbook_no_digest(event->digest)) return false;
    return relbook_system_room(book, event->project, (core_str_t){(const char *)tail.bytes, tail.len});
}

static bool is_known(const relbook_system *system, const relbook_row *row, const uint8_t *digest) {
    if (memcmp(system->now.new_digest, digest, RELEASE_DIGEST_BYTES) == 0) return true;
    return row != NULL && memcmp(system->now.old_digest, digest, RELEASE_DIGEST_BYTES) == 0;
}

static relbook_pair pair_of(const release_found_live *event) {
    relbook_pair pair = {.live = 1};
    memcpy(pair.old_digest, event->before, sizeof pair.old_digest);
    memcpy(pair.new_digest, event->digest, sizeof pair.new_digest);
    return pair;
}

static bool went_back(const relbook_pair *live, const release_found_live *event) {
    if (event->by_whom != RELEASE_FOUND_GONE_BACK || live->live == 0u || live->release == 0u) return false;
    if (memcmp(live->old_digest, event->digest, sizeof live->old_digest) != 0) return false;
    return relbook_no_digest(event->before) || memcmp(live->new_digest, event->before, sizeof live->new_digest) == 0;
}

static void ask_again(relbook_row *row, const ev_head *head) {
    row->round++;
    row->rebased = 1;
    row->agreed_step = 0;
    row->told_step = 0;
    row->told_why = 0;
    row->asked = RELBOOK_NOT_ASKED;
    row->held = 0;
    row->step_compared = 0;
    row->begun_us = head->time_us;
    memset(&row->judged, 0, sizeof row->judged);
}

static void put_under(relbook_system *system, relbook_row *row, const release_found_live *event) {
    system->before = pair_of(event);
    memcpy(system->now.old_digest, event->digest, sizeof system->now.old_digest);
    memcpy(row->old_digest, event->digest, sizeof row->old_digest);
}

static void go_back(relbook_system *system) {
    if (system->now.live != 0u) {
        system->before.result = 0;
        system->before.reason = 0;
    }
    relbook_stop_served(system, RELEASE_TAKEN_BACK, RELEASE_THE_GUARD);
}

static void take_found(relbook_book *book, uint32_t place, const ev_head *head, const release_found_live *event) {
    relbook_system *system = &book->systems[place];
    uint32_t running = relbook_running(book, place);
    relbook_row *row = running < book->count ? &book->rows[running] : NULL;
    if (went_back(relbook_serving(system), event)) {
        go_back(system);
        return;
    }
    if (is_known(system, row, event->digest)) return;
    if (row != NULL) {
        put_under(system, row, event);
        ask_again(row, head);
        return;
    }
    system->now = pair_of(event);
    memset(&system->before, 0, sizeof system->before);
}

void relbook_book_on_found_live(relbook_book *book, const ev_head *head, const release_found_live *event, ev_bytes tail) {
    core_str_t name = {(const char *)tail.bytes, tail.len};
    if (can_be_kept(book, event, tail)) take_found(book, relbook_take_system(book, event->project, name), head, event);
}
