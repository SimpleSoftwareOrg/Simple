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
    size_t place = (size_t)store_rc;
    return place < sizeof OUTCOME_WITHOUT_KEY ? OUTCOME_WITHOUT_KEY[place] : (uint8_t)HTTPS_NO_SECRET;
}

bool https_store_serves(const https *driver, core_str_t name) {
    return driver->config.keystore != NULL && keystore_serves(driver->config.keystore, name);
}

secrets_held https_store_held_at(const https *driver, uint8_t position) {
    const https_fetched *key = &driver->fetched[position];
    return (secrets_held){.name = {key->name, key->name_len}, .value = {key->value, key->value_len}};
}

static keystore_rc fetch_into(https *driver, const keystore_ask *ask, https_fetched *key) {
    core_buf_t value;
    keystore_rc store_rc;
    if (ask->name.len > sizeof key->name || !core_buf_init(&value, key->value, sizeof key->value)) return KEYSTORE_ABSENT;
    store_rc = keystore_fetch(driver->config.keystore, ask, &value);
    if (store_rc != KEYSTORE_OK) return store_rc;
    memcpy(key->name, ask->name.ptr, ask->name.len);
    key->name_len = ask->name.len;
    key->value_len = core_buf_len(&value);
    driver->fetched_count++;
    return KEYSTORE_OK;
}

core_str_t https_store_value(https *driver, const keystore_ask *ask, keystore_rc *store_rc) {
    const uint8_t next = driver->fetched_count;
    for (uint8_t position = 0; position < next; position++) {
        const secrets_held held = https_store_held_at(driver, position);
        if (core_str_eq(held.name, ask->name)) return held.value;
    }
    *store_rc = next < HTTPS_STORE_KEYS ? fetch_into(driver, ask, &driver->fetched[next]) : KEYSTORE_ABSENT;
    return *store_rc == KEYSTORE_OK ? https_store_held_at(driver, next).value : (core_str_t){NULL, 0};
}

void https_store_wipe(https *driver) {
    if (driver->config.keystore == NULL) return;
    https_wipe(driver->fetched, sizeof driver->fetched);
    driver->fetched_count = 0;
}
