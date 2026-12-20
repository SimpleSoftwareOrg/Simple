#include <string.h>

#include "systems/inbox/sources/submit_ask/src/submit_ask_internal.h"

const char *submit_ask_reason_text(uint8_t reason) {
    static const char *const texts[SOURCES_SUBMIT_REASON_DIGEST + 1] = {
        "",
        "refused: caller not permitted.",
        "refused: slow down.",
        "refused: unknown site.",
        "refused: upload the text and pass its blob reference.",
        "refused: text exceeds 1048576 bytes.",
        "refused: invalid blob hash.",
        "refused: invalid time.",
        "refused: invalid argument.",
        "refused: too many message ids (max 32).",
        "refused: inbox submit is not available.",
        "refused: send a 64-character lowercase hex digest.",
    };
    if (reason > SOURCES_SUBMIT_REASON_DIGEST) return texts[SOURCES_SUBMIT_REASON_UNAVAILABLE];
    return texts[reason];
}

uint32_t submit_ask_rate_limit(const submit_ask_book *book) {
    if (book == NULL || book->rate_per_hour == 0) return SOURCES_SUBMIT_RATE_DEFAULT;
    return book->rate_per_hour <= SOURCES_SUBMIT_RATE_MAX ? book->rate_per_hour : SOURCES_SUBMIT_RATE_MAX;
}

uint32_t submit_ask_max_text_bytes(const submit_ask_book *book) {
    if (book == NULL || book->max_text_bytes == 0) return SOURCES_SUBMIT_TEXT_BYTES_MAX;
    return book->max_text_bytes <= SOURCES_SUBMIT_TEXT_BYTES_MAX ? book->max_text_bytes
                                                                 : SOURCES_SUBMIT_TEXT_BYTES_MAX;
}

uint32_t submit_ask_site_count(const submit_ask_book *book) {
    if (book == NULL) return 0;
    return book->site_count <= SOURCES_SUBMIT_SITES_MAX ? book->site_count : SOURCES_SUBMIT_SITES_MAX;
}

bool submit_ask_site_allowed(const submit_ask_book *book, core_str_t site) {
    uint32_t limit = submit_ask_site_count(book);
    if (book == NULL || site.ptr == NULL || site.len == 0 || site.len > SOURCES_SUBMIT_SITE_NAME_MAX) {
        return false;
    }
    for (uint32_t index = 0; index < limit; index++) {
        const submit_ask_site_slot *slot = &book->sites[index];
        if (slot->used == 0 || slot->name_bytes != site.len) continue;
        if (memcmp(slot->name, site.ptr, site.len) == 0) return true;
    }
    return false;
}

uint32_t submit_ask_worker_count(const submit_ask_book *book) {
    if (book == NULL) return 0;
    return book->worker_count <= SOURCES_SUBMIT_WORKERS_MAX ? book->worker_count : SOURCES_SUBMIT_WORKERS_MAX;
}

bool submit_ask_worker_allowed(const submit_ask_book *book, const uint8_t worker_hash[SOURCES_HASH_BYTES]) {
    uint32_t limit = submit_ask_worker_count(book);
    if (book == NULL || worker_hash == NULL || submit_ask_all_zero(worker_hash, SOURCES_HASH_BYTES)) {
        return false;
    }
    for (uint32_t index = 0; index < limit; index++) {
        if (memcmp(book->workers[index], worker_hash, SOURCES_HASH_BYTES) == 0) return true;
    }
    return false;
}

uint32_t submit_ask_dedup_count(const submit_ask_book *book) {
    if (book == NULL) return 0;
    return book->dedup_count <= SOURCES_SUBMIT_DEDUP_CAP ? book->dedup_count : SOURCES_SUBMIT_DEDUP_CAP;
}

bool submit_ask_dedup_seen(const submit_ask_book *book, const uint8_t dedup_hash[SOURCES_HASH_BYTES]) {
    uint32_t limit = submit_ask_dedup_count(book);
    if (book == NULL || dedup_hash == NULL) return false;
    for (uint32_t index = 0; index < limit; index++) {
        if (memcmp(book->dedup[index], dedup_hash, SOURCES_HASH_BYTES) == 0) return true;
    }
    return false;
}

uint32_t submit_ask_accepted_count(const submit_ask_book *book) {
    return book == NULL ? 0 : book->accepted_count;
}

uint32_t submit_ask_refused_count(const submit_ask_book *book) {
    return book == NULL ? 0 : book->refused_count;
}

uint32_t submit_ask_refused_reason_count(const submit_ask_book *book, uint8_t reason) {
    if (book == NULL || reason >= SUBMIT_ASK_REASON_BUCKETS) return 0;
    return book->refused_by_reason[reason];
}

uint32_t submit_ask_rate_used(const submit_ask_book *book, const uint8_t worker_hash[SOURCES_HASH_BYTES],
                              int64_t now_utc) {
    const submit_ask_rate_slot *slot = NULL;
    uint32_t active = 0;
    uint32_t limit;
    if (book == NULL || worker_hash == NULL) return 0;
    for (uint32_t index = 0; index < SOURCES_SUBMIT_WORKERS_MAX; index++) {
        if (memcmp(book->rates[index].worker_hash, worker_hash, SOURCES_HASH_BYTES) == 0) {
            slot = &book->rates[index];
            break;
        }
    }
    if (slot == NULL) return 0;
    limit = slot->count <= SOURCES_SUBMIT_RATE_MAX ? slot->count : SOURCES_SUBMIT_RATE_MAX;
    for (uint32_t index = 0; index < limit; index++) {
        int64_t stamp = slot->times[index];
        if (now_utc < stamp || now_utc - stamp < SOURCES_SUBMIT_RATE_WINDOW_S) active += 1U;
    }
    return active;
}
