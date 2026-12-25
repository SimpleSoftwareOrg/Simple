#include <string.h>

#include "lib/drv/personkeys/src/personkeys_parts.h"
#include "mbedtls/platform_util.h"

static bool dir_ok(ports_kfs_t dir, core_str_t file) {
    return dir.ops != NULL && dir.ops->read_all != NULL && dir.ops->replace != NULL && file.ptr != NULL && file.len > 0u;
}

static bool config_ok(const personkeys_config *config) {
    if (config == NULL || !dir_ok(config->dir, config->file) || !dir_ok(config->list_dir, config->list_file)) return false;
    if (config->dir.ctx == config->list_dir.ctx && core_str_eq(config->file, config->list_file)) return false;
    return config->random.ops != NULL && config->random.ops->fill != NULL;
}

void personkeys_forget(personkeys *store) {
    if (store != NULL) mbedtls_platform_zeroize(store, sizeof *store);
}

static personkeys_rc begin(personkeys *store) {
    personkeys_digest_key *digest = &store->book.digests[0];
    personkeys_row *row = personkeys_insert(store, 0, (personkeys_owner){.number = 0, .sort = PERSONSEAL_OF_PERSON});
    row->versions = 1;
    personkeys_number_put(digest->number, sizeof digest->number, 1);
    store->settled = false;
    if (!personkeys_draw(store, digest->key, sizeof digest->key)) return PERSONKEYS_E_RANDOM;
    return personkeys_draw(store, row->keys[0], sizeof row->keys[0]) ? PERSONKEYS_OK : PERSONKEYS_E_RANDOM;
}

static personkeys_rc read_both(personkeys *store, size_t *listed) {
    personkeys_rc book = personkeys_book_load(store);
    bool new_store = book == PERSONKEYS_E_ABSENT && store->config.may_begin;
    if (book != PERSONKEYS_OK && !new_store) return book;
    personkeys_rc list = personkeys_list_load(store, listed);
    if (list == PERSONKEYS_E_ABSENT && !new_store) return PERSONKEYS_E_LIST;
    if (list != PERSONKEYS_OK && list != PERSONKEYS_E_ABSENT) return list;
    return new_store ? begin(store) : PERSONKEYS_OK;
}

static personkeys_rc destroy_again(personkeys *store, size_t listed) {
    for (size_t place = 0; place < listed; place++) {
        const personkeys_gone *gone = &store->list.rows[place];
        if (gone->lives > 0u) continue;
        uint32_t day = personkeys_number(gone->day, sizeof gone->day);
        personkeys_rc result = personkeys_bury(store, personkeys_owner_of(gone->owner), day);
        if (result != PERSONKEYS_OK) return result;
    }
    return PERSONKEYS_OK;
}

static void numbers_agree(personkeys *store, size_t listed) {
    uint32_t in_list = personkeys_number(store->list.head.last_waiting, sizeof store->list.head.last_waiting);
    if (in_list != store->last_waiting) store->settled = false;
    if (in_list > store->last_waiting) store->last_waiting = in_list;
    if (personkeys_list_fill(store) != listed) store->settled = false;
}

static personkeys_rc start(personkeys *store) {
    size_t listed = 0;
    store->settled = true;
    personkeys_rc result = read_both(store, &listed);
    if (result != PERSONKEYS_OK) return result;
    personkeys_forget_unlisted(store, listed);
    result = destroy_again(store, listed);
    if (result != PERSONKEYS_OK) return result;
    numbers_agree(store, listed);
    bool written = !store->settled;
    store->erasures = personkeys_erased(store);
    result = personkeys_settle(store);
    store->settled = written;
    return result;
}

personkeys_rc personkeys_start(personkeys *store, const personkeys_config *config) {
    if (store == NULL) return PERSONKEYS_E_ARG;
    personkeys_forget(store);
    if (!config_ok(config)) return PERSONKEYS_E_ARG;
    store->config = *config;
    personkeys_rc result = start(store);
    if (result != PERSONKEYS_OK) personkeys_forget(store);
    store->open = result == PERSONKEYS_OK;
    return result;
}
