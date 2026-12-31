#include <string.h>

#include "lib/drv/secrets/src/secrets_internal.h"

keybook_rc secrets_change_apply(keybook *book, const keybook_rule *rule, const secrets_change *change) {
    core_str_t name = core_str_from_cstr(rule->name);
    keybook_by person = {change->person, change->seconds, KEYBOOK_SOURCE_PERSON};
    keybook_by server = {change->person, change->seconds, KEYBOOK_SOURCE_SERVER};
    switch (change->kind) {
    case SECRETS_KEY_SET:
        return keybook_set(book, name, change->value, &person);
    case SECRETS_KEY_RENEW:
        return keybook_set(book, name, change->value, &server);
    case SECRETS_KEY_BACK:
        return keybook_back(book, name, &person);
    case SECRETS_KEY_REMOVE:
        return keybook_remove(book, name, &person);
    default:
        return KEYBOOK_BAD_ARG;
    }
}

static bool secrets_disk_take(secrets_keys *keys) {
    const ports_kfs_t *dir = &keys->config.dir;
    size_t len = 0;
    bool taken = false;
    ports_kfs_err_t result = dir->ops->read_all(dir->ctx, keys->config.file, (ports_room_t){keys->file, sizeof keys->file}, &len);
    if (result == PORTS_KFS_OK && len <= sizeof keys->file) {
        taken = keybook_read(&keys->draft, keys->file, len) == KEYBOOK_OK;
    }
    if (result == PORTS_KFS_E_NOT_FOUND && keys->book.changes == 0) {
        memcpy(&keys->draft, &keys->book, sizeof keys->draft);
        taken = true;
    }
    secrets_wipe(keys->file, sizeof keys->file);
    return taken;
}

static bool secrets_disk_is_memory(const secrets_keys *keys) {
    return memcmp(&keys->draft, &keys->book, sizeof keys->draft) == 0;
}

secrets_key_rc secrets_book_settle(secrets *store, const keybook_rule *rule, const secrets_change *change) {
    secrets_keys *keys = &store->keys;
    keybook_by nobody = {change->person, change->seconds, KEYBOOK_SOURCE_PERSON};
    bool taken = secrets_disk_take(keys);
    if (taken && secrets_disk_is_memory(keys)) {
        return SECRETS_KEY_E_FILE;
    }
    if (taken && secrets_change_apply(&keys->book, rule, change) == KEYBOOK_OK && secrets_disk_is_memory(keys)) {
        return SECRETS_KEY_OK;
    }
    keybook_rc removed = keybook_remove(&keys->book, core_str_from_cstr(rule->name), &nobody);
    keys->blocked = rule->number;
    if (removed == KEYBOOK_OK || removed == KEYBOOK_ABSENT || removed == KEYBOOK_SAME) {
        keys->state = SECRETS_BOOK_UNSURE;
    } else {
        keybook_wipe(&keys->book);
        keys->state = SECRETS_BOOK_UNUSABLE;
    }
    return SECRETS_KEY_E_UNSURE;
}
