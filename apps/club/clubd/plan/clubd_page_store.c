#include "apps/club/clubd/plan/clubd_page_store.h"

#include "lib/base/core/buf.h"

static const char *const store_link_names[CLUBD_STORE_LINKS] = {"unlock", "key_1", "key_2", "key_3"};
static const char STORE_UNLOCK[] = "/ui/vault/unseal";
static const char STORE_KEY[] = "/ui/vault/secrets/posting/edit/";

static void store_put_entry(core_buf_t *out, const char *name) {
    for (size_t place = 0; name[place] != '\0'; place++) {
        char sign = name[place];
        if (sign >= 'A' && sign <= 'Z') sign = "abcdefghijklmnopqrstuvwxyz"[sign - 'A'];
        core_buf_put_char(out, sign == '_' ? '-' : sign);
    }
}

size_t clubd_page_store_links(core_str_t base, clubd_store_room *room, blockpage_link *links) {
    size_t count = 0;
    for (size_t index = 0; index < CLUBD_STORE_LINKS; index++) {
        core_buf_t address;
        if (!core_buf_init(&address, room->addresses[index], sizeof room->addresses[index])) continue;
        core_buf_put_str(&address, base);
        core_buf_put_str(&address, core_str_from_cstr(index == 0 ? STORE_UNLOCK : STORE_KEY));
        if (index > 0) store_put_entry(&address, posting_keys_rules[index - 1].name);
        if (core_buf_overflow(&address)) continue;
        links[count] = (blockpage_link){.name = core_str_from_cstr(store_link_names[index]), .address = core_buf_str(&address)};
        count++;
    }
    return count;
}
