#include "apps/club/clubd/plan/clubd_page_store.h"

#include "lib/base/core/buf.h"

_Static_assert((int)KEYCARD_KEYS == (int)POSTING_KEYS_ROWS, "every key has a link");

static const char *const store_link_names[CLUBD_STORE_LINKS] = {"store", "key_1", "key_2", "key_3"};
static const char STORE_UNLOCK[] = "/ui/vault/unseal";
static const char STORE_KEYS[] = "/ui/vault/secrets/posting/list";
static const char STORE_KEY[] = "/ui/vault/secrets/posting/edit/";

static void store_put_entry(core_buf_t *out, const char *name) {
    for (size_t place = 0; name[place] != '\0'; place++) {
        char sign = name[place];
        if (sign >= 'A' && sign <= 'Z') sign = "abcdefghijklmnopqrstuvwxyz"[sign - 'A'];
        core_buf_put_char(out, sign == '_' ? '-' : sign);
    }
}

static void store_put_way(core_buf_t *out, uint32_t way) {
    if (way == KEYCARD_GO_UNLOCK) core_buf_put_str(out, core_str_from_cstr(STORE_UNLOCK));
    if (way == KEYCARD_GO_KEYS) core_buf_put_str(out, core_str_from_cstr(STORE_KEYS));
    if (way < KEYCARD_GO_KEY) return;
    core_buf_put_str(out, core_str_from_cstr(STORE_KEY));
    store_put_entry(out, posting_keys_rules[way - KEYCARD_GO_KEY].name);
}

static uint32_t store_way(const keycard_ask *ask, uint32_t index) {
    if (index == 0) return keycard_go(ask);
    return ask->show == KEYCARD_SHOW_WRONG && keycard_adds(ask, index - 1) ? KEYCARD_GO_KEY + index - 1 : KEYCARD_GO_NOWHERE;
}

size_t clubd_page_store_links(core_str_t base, const keycard_ask *ask, clubd_store_room *room, blockpage_link *links) {
    size_t count = 0;
    for (uint32_t index = 0; index < CLUBD_STORE_LINKS; index++) {
        uint32_t way = store_way(ask, index);
        core_buf_t address;
        if (way == KEYCARD_GO_NOWHERE || !core_buf_init(&address, room->addresses[index], sizeof room->addresses[index])) continue;
        core_buf_put_str(&address, base);
        store_put_way(&address, way);
        if (core_buf_overflow(&address)) continue;
        links[count] = (blockpage_link){.name = core_str_from_cstr(store_link_names[index]), .address = core_buf_str(&address)};
        count++;
    }
    return count;
}
