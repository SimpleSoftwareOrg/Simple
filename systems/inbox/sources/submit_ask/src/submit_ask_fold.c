#include <string.h>

#include "systems/inbox/sources/submit_ask/src/submit_ask_internal.h"

static bool submit_ask_worker_in_list(const submit_ask_book *book, uint32_t count,
                                      const uint8_t target[SOURCES_HASH_BYTES]) {
    for (uint32_t index = 0; index < count; index++) {
        if (memcmp(book->workers[index], target, SOURCES_HASH_BYTES) == 0) return true;
    }
    return false;
}

static uint32_t submit_ask_find_rate_slot(const submit_ask_book *book,
                                          const uint8_t worker_hash[SOURCES_HASH_BYTES]) {
    for (uint32_t index = 0; index < SOURCES_SUBMIT_WORKERS_MAX; index++) {
        if (memcmp(book->rates[index].worker_hash, worker_hash, SOURCES_HASH_BYTES) == 0) return index;
    }
    return SOURCES_SUBMIT_WORKERS_MAX;
}

static void submit_ask_sync_rate_slot(submit_ask_book *book, const uint8_t worker_hash[SOURCES_HASH_BYTES]) {
    if (submit_ask_find_rate_slot(book, worker_hash) < SOURCES_SUBMIT_WORKERS_MAX) return;
    for (uint32_t index = 0; index < SOURCES_SUBMIT_WORKERS_MAX; index++) {
        if (!submit_ask_worker_in_list(book, book->worker_count, book->rates[index].worker_hash)) {
            memset(&book->rates[index], 0, sizeof book->rates[index]);
            memcpy(book->rates[index].worker_hash, worker_hash, SOURCES_HASH_BYTES);
            return;
        }
    }
}

static void submit_ask_apply_workers(submit_ask_book *book, const sources_submit_settings *event) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < SOURCES_SUBMIT_WORKERS_MAX; index++) {
        memset(book->workers[index], 0, SOURCES_HASH_BYTES);
    }
    for (uint32_t index = 0; index < event->worker_count; index++) {
        const uint8_t *hash = event->workers + index * SOURCES_HASH_BYTES;
        if (submit_ask_all_zero(hash, SOURCES_HASH_BYTES)) continue;
        if (submit_ask_worker_in_list(book, kept, hash)) continue;
        memcpy(book->workers[kept], hash, SOURCES_HASH_BYTES);
        kept += 1U;
    }
    book->worker_count = kept;
    for (uint32_t index = 0; index < kept; index++) {
        submit_ask_sync_rate_slot(book, book->workers[index]);
    }
}

static void submit_ask_apply_sites(submit_ask_book *book, const sources_submit_settings *event, ev_bytes tail) {
    uint32_t expected = (uint32_t)event->site_count * SOURCES_SUBMIT_SITE_BYTES;
    uint32_t kept = 0;
    if (tail.bytes == NULL || tail.len != expected) return;
    memset(book->sites, 0, sizeof book->sites);
    for (uint32_t index = 0; index < event->site_count; index++) {
        sources_submit_site row;
        memcpy(&row, tail.bytes + index * SOURCES_SUBMIT_SITE_BYTES, sizeof row);
        if (!submit_ask_site_name_valid(row.name, row.name_bytes)) continue;
        memcpy(book->sites[kept].name, row.name, row.name_bytes);
        book->sites[kept].name_bytes = row.name_bytes;
        book->sites[kept].used = 1U;
        kept += 1U;
    }
    book->site_count = kept;
}

void submit_ask_book_on_settings(void *state, const ev_head *head, const sources_submit_settings *event,
                                 ev_bytes tail) {
    submit_ask_book *book = state;
    (void)head;
    if (book == NULL || event == NULL) return;
    if (event->worker_count > SOURCES_SUBMIT_WORKERS_MAX || event->site_count > SOURCES_SUBMIT_SITES_MAX) return;
    if (event->rate_per_hour > SOURCES_SUBMIT_RATE_MAX) return;
    if (event->max_text_bytes > SOURCES_SUBMIT_TEXT_BYTES_MAX) return;
    if (event->rate_per_hour > 0) book->rate_per_hour = event->rate_per_hour;
    if (event->max_text_bytes > 0) book->max_text_bytes = event->max_text_bytes;
    submit_ask_apply_workers(book, event);
    submit_ask_apply_sites(book, event, tail);
}

static void submit_ask_record_rate(submit_ask_book *book, const uint8_t worker_hash[SOURCES_HASH_BYTES],
                                   int64_t submitted_utc) {
    uint32_t slot_idx = submit_ask_find_rate_slot(book, worker_hash);
    submit_ask_rate_slot *slot;
    uint32_t pos;
    if (slot_idx >= SOURCES_SUBMIT_WORKERS_MAX) return;
    slot = &book->rates[slot_idx];
    pos = slot->next % SOURCES_SUBMIT_RATE_MAX;
    slot->times[pos] = submitted_utc;
    slot->next = (pos + 1U) % SOURCES_SUBMIT_RATE_MAX;
    if (slot->count < SOURCES_SUBMIT_RATE_MAX) slot->count += 1U;
}

void submit_ask_book_on_seen(void *state, const ev_head *head, const sources_submit_seen *event) {
    submit_ask_book *book = state;
    uint32_t pos;
    (void)head;
    if (book == NULL || event == NULL || event->submitted_utc < 0) return;
    pos = book->dedup_next % SOURCES_SUBMIT_DEDUP_CAP;
    memcpy(book->dedup[pos], event->dedup_hash, SOURCES_HASH_BYTES);
    book->dedup_next = (pos + 1U) % SOURCES_SUBMIT_DEDUP_CAP;
    if (book->dedup_count < SOURCES_SUBMIT_DEDUP_CAP) book->dedup_count += 1U;
    if (book->accepted_count < UINT32_MAX) book->accepted_count += 1U;
    submit_ask_record_rate(book, event->worker_hash, event->submitted_utc);
}

void submit_ask_book_on_refused(void *state, const ev_head *head, const sources_submit_refused *event) {
    submit_ask_book *book = state;
    (void)head;
    if (book == NULL || event == NULL) return;
    if (book->refused_count < UINT32_MAX) book->refused_count += 1U;
    if (event->reason < SUBMIT_ASK_REASON_BUCKETS && book->refused_by_reason[event->reason] < UINT32_MAX) {
        book->refused_by_reason[event->reason] += 1U;
    }
}
