#include "lib/drv/secrets/src/secrets_internal.h"

core_str_t secrets_local(const secrets *store, core_str_t name) {
    const keybook_rule *rule;
    if (store == NULL || !secrets_view_ok(name) || name.len == 0) {
        return secrets_none();
    }
    rule = secrets_book_rule(store, name);
    if (rule != NULL) {
        return rule->host_count == 0 ? secrets_rule_value(store, rule) : secrets_none();
    }
    if (credfile_hosts_of(&store->index, name).count != 0) {
        return secrets_none();
    }
    return credfile_value(&store->index, name);
}

static core_str_t bound_value(const secrets *store, core_str_t name, core_str_t host) {
    credfile_hosts hosts;
    const keybook_rule *rule = secrets_book_rule(store, name);
    if (rule != NULL) {
        return secrets_book_for_host(store, rule, host);
    }
    hosts = credfile_hosts_of(&store->index, name);
    for (uint32_t position = 0; position < hosts.count && position < CREDFILE_HOSTS; position++) {
        if (secrets_same_host(host, hosts.host[position])) {
            return credfile_value(&store->index, name);
        }
    }
    return secrets_none();
}

core_str_t secrets_for_host(const secrets *store, core_str_t name, core_str_t host) {
    if (store == NULL || !secrets_view_ok(name) || name.len == 0 || !secrets_view_ok(host)) {
        return secrets_none();
    }
    return secrets_withheld(store, name) ? secrets_none() : bound_value(store, name, host);
}

static secrets_held held_none(void) {
    return (secrets_held){.name = secrets_none(), .value = secrets_none()};
}

static secrets_held bound_entry(const secrets *store, const credfile_entry *entry, core_str_t host) {
    core_str_t name = {store->index.bytes + entry->key_at, entry->key_len};
    if (entry->kind != CREDFILE_SECRET || secrets_book_rule(store, name) != NULL) {
        return held_none();
    }
    return (secrets_held){.name = name, .value = bound_value(store, name, host)};
}

static secrets_held configured_at(const secrets *store, core_str_t host, uint32_t *left) {
    for (uint32_t entry = 0; entry < store->index.count && entry < CREDFILE_KEYS; entry++) {
        secrets_held held = bound_entry(store, &store->index.entry[entry], host);
        if (held.value.len == 0) {
            continue;
        }
        if (*left == 0) {
            return held;
        }
        (*left)--;
    }
    return held_none();
}

secrets_held secrets_held_at(const secrets *store, core_str_t host, uint16_t position) {
    uint32_t left = position;
    secrets_held held;
    if (store == NULL || !secrets_view_ok(host) || host.len == 0) {
        return held_none();
    }
    held = configured_at(store, host, &left);
    if (held.value.len == 0) {
        held = secrets_book_at(store, host, &left);
    }
    if (held.value.len > 0) {
        return held;
    }
    return (secrets_held){.name = secrets_none(), .value = secrets_taken_at(store, host, left)};
}

core_str_t secrets_for_host_at(const secrets *store, core_str_t host, uint16_t position) {
    return secrets_held_at(store, host, position).value;
}
