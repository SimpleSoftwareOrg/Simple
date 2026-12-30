#include <string.h>

#include "lib/base/core/units.h"
#include "systems/inbox/sources/hooks_in/src/hooks_in_internal.h"

enum { DOTS_BYTES = sizeof ".." - 1 };

bool hooks_in_valid_product(uint8_t product) {
    return product == SOURCES_HOOK_PRODUCT_PAGE || product == SOURCES_HOOK_PRODUCT_INSTAGRAM;
}

bool hooks_in_all_zero(const uint8_t *bytes, size_t count) {
    if (bytes == NULL) return true;
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static bool hooks_in_segment_byte(unsigned char symbol) {
    if ((symbol >= 'A' && symbol <= 'Z') || (symbol >= 'a' && symbol <= 'z')) return true;
    if (symbol >= '0' && symbol <= '9') return true;
    return symbol == '-' || symbol == '.' || symbol == '_' || symbol == '~';
}

static bool hooks_in_segment_range(const char *bytes, uint32_t length) {
    if (bytes == NULL) return false;
    if (length < 1U) return false;
    return length <= HOOKS_IN_ID_MAX_BYTES;
}

static bool hooks_in_segment_dot_run(const char *bytes, uint32_t length) {
    if (bytes[0] != '.') return true;
    if (length == 1U) return false;
    return !(length == DOTS_BYTES && bytes[1] == '.');
}

bool hooks_in_segment_ok(const char *bytes, uint32_t length) {
    if (!hooks_in_segment_range(bytes, length)) return false;
    if (!hooks_in_segment_dot_run(bytes, length)) return false;
    for (uint32_t index = 0U; index < length; index++) {
        if (!hooks_in_segment_byte((unsigned char)bytes[index])) return false;
    }
    return true;
}

uint16_t hooks_in_sat_inc16(uint16_t value) {
    uint32_t next = (uint32_t)value + 1U;
    uint16_t out = 0;
    if (value == UINT16_MAX) return UINT16_MAX;
    memcpy(&out, &next, sizeof out);
    return out;
}

uint32_t hooks_in_sat_add32(uint32_t left, uint32_t right) {
    if (left > UINT32_MAX - right) return UINT32_MAX;
    return left + right;
}

int64_t hooks_in_add_window(int64_t base_utc, uint32_t window_s) {
    int64_t safe_base = base_utc < 0 ? 0 : base_utc;
    int64_t delta = (int64_t)window_s;
    if (safe_base > INT64_MAX - delta) return INT64_MAX;
    return safe_base + delta;
}

int64_t hooks_in_normalize_utc(int64_t raw_time) {
    static const int64_t hooks_in_ms_threshold = 1000000000000LL;
    if (raw_time < 0) return 0;
    if (raw_time >= hooks_in_ms_threshold) return raw_time / CORE_MILLIS_PER_SECOND;
    return raw_time;
}

uint8_t hooks_in_channel_for(uint8_t product, bool is_comment) {
    if (product == SOURCES_HOOK_PRODUCT_PAGE) {
        return is_comment ? SOURCES_CHANNEL_PAGE_COMMENT : SOURCES_CHANNEL_PAGE_MESSAGE;
    }
    return is_comment ? SOURCES_CHANNEL_INSTAGRAM_COMMENT : SOURCES_CHANNEL_INSTAGRAM_MESSAGE;
}

bool hooks_in_size_to_u32(size_t value, uint32_t limit, uint32_t *out_value) {
    if (out_value == NULL || value > (size_t)limit) return false;
    memcpy(out_value, &value, sizeof *out_value);
    return true;
}

bool hooks_in_size_to_u16(size_t value, uint16_t limit, uint16_t *out_value) {
    if (out_value == NULL || value > (size_t)limit) return false;
    memcpy(out_value, &value, sizeof *out_value);
    return true;
}

static bool valid_hook_channel(uint8_t channel) {
    return channel >= SOURCES_CHANNEL_PAGE_MESSAGE && channel <= SOURCES_CHANNEL_INSTAGRAM_COMMENT;
}

static void store_accounts(hooks_in_book *book, uint8_t count, ev_bytes tail) {
    uint32_t needed = (uint32_t)count * SOURCES_HOOK_ACCOUNT_BYTES;
    memset(book->accounts, 0, sizeof book->accounts);
    book->account_count = 0;
    if (count == 0 || tail.bytes == NULL || tail.len < needed) return;
    for (uint8_t index = 0; index < count; index++) {
        sources_hook_account item;
        memcpy(&item, tail.bytes + (uint32_t)index * SOURCES_HOOK_ACCOUNT_BYTES, sizeof item);
        if (!hooks_in_valid_product(item.product) || hooks_in_all_zero(item.account_hash, SOURCES_HASH_BYTES)) {
            continue;
        }
        memcpy(book->accounts[book->account_count].account_hash, item.account_hash, SOURCES_HASH_BYTES);
        book->accounts[book->account_count].product = item.product;
        book->accounts[book->account_count].used = 1;
        book->account_count += 1U;
    }
}

void hooks_in_book_on_settings(void *state, const ev_head *head, const sources_hook_settings *event,
                               ev_bytes tail) {
    hooks_in_book *book = state;
    (void)head;
    if (book == NULL || event == NULL) return;
    if (event->account_count > SOURCES_HOOK_ACCOUNTS_MAX) return;
    if (event->dm_window_s > SOURCES_HOOK_WINDOW_MAX_S) return;
    if (event->comment_window_s > SOURCES_HOOK_WINDOW_MAX_S) return;
    if (event->dm_window_s > 0) book->dm_window_s = event->dm_window_s;
    if (event->comment_window_s > 0) book->comment_window_s = event->comment_window_s;
    store_accounts(book, event->account_count, tail);
}

void hooks_in_book_on_enabled_set(void *state, const ev_head *head, const sources_source_enabled_set *event) {
    hooks_in_book *book = state;
    (void)head;
    if (book == NULL || event == NULL || event->channel != SOURCES_CHANNEL_PAGE_MESSAGE) return;
    if (event->enabled > 1U || !hooks_in_all_zero(event->reserved, sizeof event->reserved)) return;
    book->disabled = event->enabled == 0U ? 1U : 0U;
}

void hooks_in_book_on_seen(void *state, const ev_head *head, const sources_hook_seen *event) {
    hooks_in_book *book = state;
    uint32_t slot;
    (void)head;
    if (book == NULL || event == NULL || !valid_hook_channel(event->channel)) return;
    if (hooks_in_all_zero(event->ext_id_hash, SOURCES_HASH_BYTES)) return;
    slot = book->dedup_next % SOURCES_HOOK_DEDUP_CAP;
    memcpy(book->dedup[slot], event->ext_id_hash, SOURCES_HASH_BYTES);
    book->dedup_next = (slot + 1U) % SOURCES_HOOK_DEDUP_CAP;
    if (book->dedup_count < SOURCES_HOOK_DEDUP_CAP) book->dedup_count += 1U;
}

void hooks_in_book_on_ended(void *state, const ev_head *head, const sources_hook_ended *event) {
    hooks_in_book *book = state;
    (void)head;
    if (book == NULL || event == NULL || !hooks_in_valid_product(event->product)) return;
    book->counters.bodies = hooks_in_sat_add32(book->counters.bodies, 1U);
    book->counters.accepted = hooks_in_sat_add32(book->counters.accepted, event->accepted);
    book->counters.no_text = hooks_in_sat_add32(book->counters.no_text, event->no_text);
    book->counters.malformed = hooks_in_sat_add32(book->counters.malformed, event->malformed);
    book->counters.wrong_account = hooks_in_sat_add32(book->counters.wrong_account, event->wrong_account);
    book->counters.echo = hooks_in_sat_add32(book->counters.echo, event->echo);
    book->counters.own_sender = hooks_in_sat_add32(book->counters.own_sender, event->own_sender);
    book->counters.removed = hooks_in_sat_add32(book->counters.removed, event->removed);
    book->counters.duplicate = hooks_in_sat_add32(book->counters.duplicate, event->duplicate);
    book->counters.cut = hooks_in_sat_add32(book->counters.cut, event->cut);
}

uint32_t hooks_in_dm_window_s(const hooks_in_book *book) {
    if (book == NULL || book->dm_window_s == 0 || book->dm_window_s > SOURCES_HOOK_WINDOW_MAX_S) {
        return HOOKS_IN_DM_WINDOW_DEFAULT_S;
    }
    return book->dm_window_s;
}

uint32_t hooks_in_comment_window_s(const hooks_in_book *book) {
    if (book == NULL || book->comment_window_s == 0 || book->comment_window_s > SOURCES_HOOK_WINDOW_MAX_S) {
        return HOOKS_IN_COMMENT_WINDOW_DEFAULT_S;
    }
    return book->comment_window_s;
}

uint32_t hooks_in_account_count(const hooks_in_book *book) {
    if (book == NULL) return 0;
    return book->account_count > SOURCES_HOOK_ACCOUNTS_MAX ? SOURCES_HOOK_ACCOUNTS_MAX : book->account_count;
}

bool hooks_in_account_allowed(const hooks_in_book *book, uint8_t product,
                              const uint8_t account_hash[SOURCES_HASH_BYTES]) {
    uint32_t count = hooks_in_account_count(book);
    if (book == NULL || account_hash == NULL || !hooks_in_valid_product(product)) return false;
    if (hooks_in_all_zero(account_hash, SOURCES_HASH_BYTES)) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (book->accounts[index].used == 0 || book->accounts[index].product != product) continue;
        if (memcmp(book->accounts[index].account_hash, account_hash, SOURCES_HASH_BYTES) == 0) return true;
    }
    return false;
}

uint32_t hooks_in_dedup_count(const hooks_in_book *book) {
    if (book == NULL) return 0;
    return book->dedup_count > SOURCES_HOOK_DEDUP_CAP ? SOURCES_HOOK_DEDUP_CAP : book->dedup_count;
}

bool hooks_in_dedup_seen(const hooks_in_book *book, const uint8_t ext_id_hash[SOURCES_HASH_BYTES]) {
    uint32_t count = hooks_in_dedup_count(book);
    if (book == NULL || ext_id_hash == NULL) return false;
    for (uint32_t index = 0; index < count; index++) {
        if (memcmp(book->dedup[index], ext_id_hash, SOURCES_HASH_BYTES) == 0) return true;
    }
    return false;
}

hooks_in_counters hooks_in_counters_of(const hooks_in_book *book) {
    hooks_in_counters empty;
    memset(&empty, 0, sizeof empty);
    if (book == NULL) return empty;
    return book->counters;
}
