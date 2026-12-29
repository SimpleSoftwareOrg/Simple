#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/src/https_internal.h"

static const uint8_t OUTCOME_WITHOUT_KEY[] = {
    [KEYSTORE_OK] = HTTPS_NO_SECRET,          [KEYSTORE_LOCKED] = HTTPS_NO_SECRET,
    [KEYSTORE_ABSENT] = HTTPS_NO_SECRET,      [KEYSTORE_REFUSED] = HTTPS_NO_SECRET,
    [KEYSTORE_UNREACHABLE] = HTTPS_NO_SECRET, [KEYSTORE_BAD_ANSWER] = HTTPS_NO_SECRET,
};

uint8_t https_store_outcome(keystore_rc store_rc) {
    const size_t place = (size_t)store_rc;
    return OUTCOME_WITHOUT_KEY[place < sizeof OUTCOME_WITHOUT_KEY ? place : KEYSTORE_OK];
}

bool https_store_serves(const https *driver, core_str_t name) {
    return driver->config.keystore != NULL && keystore_serves(driver->config.keystore, name);
}

secrets_held https_store_held_at(const https *driver, uint8_t position) {
    const https_fetched *key = &driver->fetched[position];
    return (secrets_held){.name = {key->name, key->name_len}, .value = {key->value, key->value_len}};
}

static const core_str_t NOTHING = {NULL, 0};

static keystore_rc fetch_into(https *driver, const keystore_ask *ask, https_fetched *key) {
    core_buf_t value;
    keystore_rc store_rc;
    if (ask->name.len > sizeof key->name || !core_buf_init(&value, key->value, sizeof key->value)) return KEYSTORE_ABSENT;
    store_rc = keystore_fetch(driver->config.keystore, ask, &value);
    if (store_rc != KEYSTORE_OK) return store_rc;
    memcpy(key->name, ask->name.ptr, ask->name.len);
    key->name_len = ask->name.len;
    key->value_len = core_buf_len(&value);
    key->apart = false;
    driver->fetched_count++;
    return KEYSTORE_OK;
}

static https_fetched *fetched_named(https *driver, core_str_t name) {
    for (uint8_t position = 0; position < driver->fetched_count; position++) {
        if (core_str_eq(https_store_held_at(driver, position).name, name)) return &driver->fetched[position];
    }
    return NULL;
}

static https_fetched *fetched_once(https *driver, const keystore_ask *ask, keystore_rc *store_rc) {
    const uint8_t next = driver->fetched_count;
    https_fetched *key = fetched_named(driver, ask->name);
    if (key != NULL) return key;
    *store_rc = next < HTTPS_STORE_KEYS ? fetch_into(driver, ask, &driver->fetched[next]) : KEYSTORE_ABSENT;
    return *store_rc == KEYSTORE_OK ? &driver->fetched[next] : NULL;
}

void https_name_asked(https_filled *filled, core_str_t name) {
    size_t kept = name.len < SECRETS_NAME_MAX ? name.len : SECRETS_NAME_MAX;
    if (name.ptr != NULL) memcpy(filled->name, name.ptr, kept);
    filled->name_len = (uint8_t)(name.ptr != NULL ? kept : 0u);
}

static bool beside_known(https *driver, const keybook_rule *rule, https_filled *filled, secrets_held *beside) {
    const keystore_ask ask = {.name = core_str_from_cstr(rule->name), .host = core_str_from_cstr(rule->hosts[0])};
    const https_fetched *key;
    keystore_rc store_rc = KEYSTORE_OK;
    *beside = (secrets_held){.name = ask.name, .value = NOTHING};
    if (!https_store_serves(driver, ask.name)) return true;
    key = fetched_once(driver, &ask, &store_rc);
    if (key != NULL) beside->value = (core_str_t){key->value, key->value_len};
    if (key != NULL || (store_rc == KEYSTORE_ABSENT && driver->fetched_count < HTTPS_STORE_KEYS)) return true;
    filled->store_rc = store_rc;
    https_name_asked(filled, ask.name);
    return false;
}

bool https_store_apart(https *driver, const secrets_held *key, https_filled *filled) {
    const secrets *store = driver->config.secrets;
    secrets_held beside = {.name = NOTHING, .value = NOTHING};
    for (uint16_t position = 0; position <= KEYBOOK_KEYS; position++) {
        const keybook_rule *rule = secrets_bot_beside(store, key->name, position);
        if (secrets_bot_yields(store, key, &beside)) return false;
        if (rule == NULL) return true;
        if (!beside_known(driver, rule, filled, &beside)) return false;
    }
    return false;
}

core_str_t https_store_value(https *driver, const keystore_ask *ask, https_filled *filled) {
    https_fetched *key = fetched_once(driver, ask, &filled->store_rc);
    secrets_held held;
    if (key == NULL) return NOTHING;
    held = (secrets_held){.name = {key->name, key->name_len}, .value = {key->value, key->value_len}};
    key->apart = key->apart || https_store_apart(driver, &held, filled);
    return key->apart ? held.value : NOTHING;
}

void https_store_wipe(https *driver) {
    if (driver->config.keystore == NULL) return;
    https_wipe(driver->fetched, sizeof driver->fetched);
    driver->fetched_count = 0;
}
