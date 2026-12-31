#include "lib/drv/secrets/src/secrets_internal.h"

static const char secrets_book_unreadable[] = "cannot read the key book";
static const char secrets_book_damaged[] = "the key book is damaged or of another version; its keys are not used and none can be changed";
static const char secrets_book_no_salt[] = "no random bytes for a new key book";

static const char *secrets_book_start(secrets_keys *keys) {
    const ports_random_t *random = &keys->config.random;
    bool filled = random->ops->fill(random->ctx, keys->draft.salt, sizeof keys->draft.salt) == PORTS_RANDOM_OK;
    keybook_rc made = filled ? keybook_new(&keys->book, keys->draft.salt) : KEYBOOK_BAD_ARG;
    keybook_wipe(&keys->draft);
    return made == KEYBOOK_OK ? NULL : secrets_book_no_salt;
}

static const char *secrets_book_parse(secrets_keys *keys) {
    const ports_kfs_t *dir = &keys->config.dir;
    size_t len = 0;
    ports_kfs_err_t result;
    if (dir->ops == NULL) {
        return secrets_book_unreadable;
    }
    result = dir->ops->read_all(dir->ctx, keys->config.file, (ports_room_t){keys->file, sizeof keys->file}, &len);
    if (result == PORTS_KFS_E_NOT_FOUND) {
        return secrets_book_start(keys);
    }
    if (result != PORTS_KFS_OK && result != PORTS_KFS_E_TOO_BIG) {
        return secrets_book_unreadable;
    }
    if (result == PORTS_KFS_E_TOO_BIG || len > sizeof keys->file) {
        return secrets_book_damaged;
    }
    return keybook_read(&keys->book, keys->file, len) == KEYBOOK_OK ? NULL : secrets_book_damaged;
}

const char *secrets_book_read(secrets *store) {
    secrets_keys *keys = &store->keys;
    const char *cause = secrets_book_parse(keys);
    secrets_wipe(keys->file, sizeof keys->file);
    if (cause != NULL) {
        keys->state = SECRETS_BOOK_UNUSABLE;
        return cause;
    }
    keys->state = SECRETS_BOOK_READY;
    for (size_t index = 0; index < keys->config.rule_count; index++) {
        secrets_drop_taken(store, &keys->config.rules[index]);
    }
    return NULL;
}

static bool secrets_config_ok(const secrets_keys_config *config) {
    const ports_kfs_ops_t *files = config->dir.ops;
    const ports_random_ops_t *random = config->random.ops;
    if (files == NULL || files->read_all == NULL || files->replace == NULL || random == NULL || random->fill == NULL) {
        return false;
    }
    return config->file.ptr != NULL && config->file.len > 0 && keybook_rules_ok(config->rules, config->rule_count);
}

secrets_rc secrets_keys_open(secrets *store, const secrets_keys_config *config, core_buf_t *why) {
    const char *cause;
    if (store == NULL) {
        return SECRETS_E_ARG;
    }
    secrets_wipe(&store->keys, sizeof store->keys);
    if (config == NULL || why == NULL || !secrets_config_ok(config)) {
        return SECRETS_E_ARG;
    }
    store->keys.config = *config;
    cause = secrets_book_read(store);
    if (cause == NULL) {
        return SECRETS_OK;
    }
    core_buf_put_str(why, core_str_from_cstr(cause));
    return SECRETS_E_FILE;
}

bool secrets_keys_shut(secrets *store, const keybook_rule *rules, size_t count) {
    if (store == NULL) {
        return false;
    }
    secrets_wipe(&store->keys, sizeof store->keys);
    if (!keybook_rules_ok(rules, count)) {
        return false;
    }
    store->keys.config.rules = rules;
    store->keys.config.rule_count = count;
    store->keys.state = SECRETS_BOOK_UNUSABLE;
    return true;
}

static bool secrets_book_in_use(const secrets_keys *keys) {
    return keys->state == SECRETS_BOOK_READY || keys->state == SECRETS_BOOK_UNSURE;
}

static bool secrets_book_rules(const secrets_keys *keys, const keybook_rule *rule) {
    if (keys->state == SECRETS_BOOK_UNUSABLE || rule->number == keys->blocked) {
        return true;
    }
    return keybook_holds(&keys->book, core_str_from_cstr(rule->name));
}

core_str_t secrets_rule_value(const secrets *store, const keybook_rule *rule) {
    if (!secrets_book_in_use(&store->keys) || rule->number == store->keys.blocked) {
        return secrets_none();
    }
    return keybook_value(&store->keys.book, core_str_from_cstr(rule->name));
}

const keybook_rule *secrets_book_rule(const secrets *store, core_str_t name) {
    const secrets_keys *keys = &store->keys;
    for (size_t index = 0; keys->state != SECRETS_BOOK_CLOSED && index < keys->config.rule_count; index++) {
        const keybook_rule *rule = &keys->config.rules[index];
        if (core_str_eq(core_str_from_cstr(rule->name), name)) {
            return secrets_book_rules(keys, rule) ? rule : NULL;
        }
    }
    return NULL;
}

bool secrets_rule_sends(const keybook_rule *rule, core_str_t host) {
    for (uint32_t index = 0; index < rule->host_count && index < KEYBOOK_HOSTS; index++) {
        if (secrets_same_host(host, core_str_from_cstr(rule->hosts[index]))) {
            return true;
        }
    }
    return false;
}

core_str_t secrets_book_for_host(const secrets *store, const keybook_rule *rule, core_str_t host) {
    if (!secrets_rule_sends(rule, host)) {
        return secrets_none();
    }
    return secrets_rule_value(store, rule);
}

secrets_held secrets_book_at(const secrets *store, core_str_t host, uint32_t *left) {
    const secrets_keys *keys = &store->keys;
    for (size_t index = 0; secrets_book_in_use(keys) && index < keys->config.rule_count; index++) {
        const keybook_rule *rule = &keys->config.rules[index];
        core_str_t value = secrets_book_for_host(store, rule, host);
        if (value.len == 0) {
            continue;
        }
        if (*left == 0) {
            return (secrets_held){.name = core_str_from_cstr(rule->name), .value = value};
        }
        (*left)--;
    }
    return (secrets_held){.name = secrets_none(), .value = secrets_none()};
}
