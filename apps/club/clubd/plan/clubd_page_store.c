#include "apps/club/clubd/plan/clubd_page_store.h"

#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"

static const char *const store_link_names[CLUBD_STORE_LINKS] = {"store", "key_1", "key_2", "key_3"};
static const char STORE_UNLOCK[] = "/ui/vault/unseal";
static const char STORE_KEYS[] = "/ui/vault/secrets/posting/list";
static const char STORE_KEY[] = "/ui/vault/secrets/posting/edit/";

static void store_put_entry(core_buf_t *out, const char *name) {
    core_buf_put_str(out, core_str_from_cstr(STORE_KEY));
    for (size_t place = 0; name[place] != '\0'; place++) {
        char sign = core_ascii_lower(name[place]);
        if (sign == '_') sign = '-';
        core_buf_put_char(out, sign);
    }
}

static void store_put_way(core_buf_t *out, const keycard_ask *ask, uint32_t way) {
    if (way == KEYCARD_GO_UNLOCK) core_buf_put_str(out, core_str_from_cstr(STORE_UNLOCK));
    if (way == KEYCARD_GO_KEYS) core_buf_put_str(out, core_str_from_cstr(STORE_KEYS));
    if (way >= KEYCARD_GO_KEY) store_put_entry(out, ask->entries[way - KEYCARD_GO_KEY]);
}

static bool store_leads(const keycard_ask *ask, uint32_t way) {
    if (way < KEYCARD_GO_KEY) return way != KEYCARD_GO_NOWHERE;
    return way - KEYCARD_GO_KEY < KEYCARD_KEYS && ask->entries[way - KEYCARD_GO_KEY] != NULL;
}

static uint32_t store_way(const keycard_ask *ask, uint32_t index) {
    if (index == 0) return keycard_go(ask);
    return ask->show == KEYCARD_SHOW_WRONG && keycard_adds(ask, index - 1) ? KEYCARD_GO_KEY + index - 1 : KEYCARD_GO_NOWHERE;
}

size_t clubd_page_store_links(core_str_t base, const keycard_ask *ask, clubd_store_room *room, blockpage_link *links) {
    size_t count = 0;
    if (ask == NULL) return 0;
    for (uint32_t index = 0; index < CLUBD_STORE_LINKS; index++) {
        uint32_t way = store_way(ask, index);
        core_buf_t address;
        if (!store_leads(ask, way) || !core_buf_init(&address, room->addresses[index], sizeof room->addresses[index])) continue;
        core_buf_put_str(&address, base);
        store_put_way(&address, ask, way);
        if (core_buf_overflow(&address)) continue;
        links[count] = (blockpage_link){.name = core_str_from_cstr(store_link_names[index]), .address = core_buf_str(&address)};
        count++;
    }
    return count;
}

enum { STORE_MARK_BITS = 64, STORE_MARK_STEP = 8, STORE_MARK_BYTE = 0xFF, STORE_MARK_LAYOUT = 2 };

static const uint64_t store_mark_start = UINT64_C(14695981039346656037);
static const uint64_t store_mark_factor = UINT64_C(1099511628211);

static void store_mark_u64(uint64_t *hash, uint64_t value) {
    for (uint32_t shift = 0; shift < STORE_MARK_BITS; shift += STORE_MARK_STEP) {
        *hash ^= (value >> shift) & STORE_MARK_BYTE;
        *hash *= store_mark_factor;
    }
}

static void store_mark_cstr(uint64_t *hash, const char *text) {
    size_t len = 0;
    if (text != NULL) {
        while (text[len] != '\0') len++;
    }
    store_mark_u64(hash, len);
    for (size_t index = 0; index < len; index++) store_mark_u64(hash, (uint8_t)text[index]);
}

uint64_t clubd_page_store_mark(const keycard_ask *ask) {
    uint64_t hash = store_mark_start;
    if (ask == NULL) return 0;
    store_mark_u64(&hash, STORE_MARK_LAYOUT);
    store_mark_u64(&hash, ask->linked ? 1u : 0u);
    store_mark_u64(&hash, (uint32_t)ask->state);
    store_mark_u64(&hash, ask->late_limit_s);
    for (uint32_t key = 0; key < KEYCARD_KEYS; key++) {
        store_mark_u64(&hash, (uint32_t)ask->held[key]);
        store_mark_u64(&hash, ask->off[key]);
        store_mark_u64(&hash, ask->used[key] ? 1u : 0u);
        store_mark_cstr(&hash, ask->entries[key]);
    }
    return hash;
}
