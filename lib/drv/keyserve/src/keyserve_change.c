#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/keyserve/src/keyserve_internal.h"

typedef struct keyserve_passage {
    keyserve *driver;
    uint32_t number;
    keyserve_action action;
} keyserve_passage;

typedef struct keyserve_deed {
    secrets_key_kind kind;
    keyserve_action action;
    const char *done;
} keyserve_deed;

static const keyserve_deed KEYSERVE_DEEDS[] = {
    [KEYSERVE_ROUTE_SET] = {SECRETS_KEY_SET, KEYSERVE_ACTION_SET, "set"},
    [KEYSERVE_ROUTE_BACK] = {SECRETS_KEY_BACK, KEYSERVE_ACTION_BACK, "previous value brought back"},
    [KEYSERVE_ROUTE_REMOVE] = {SECRETS_KEY_REMOVE, KEYSERVE_ACTION_REMOVED, "removed"}};

const keybook_rule *keyserve_rule(const keyserve *driver, uint32_t number) {
    for (size_t index = 0; index < driver->config.rule_count; index++) {
        if (driver->config.rules[index].number == number) return &driver->config.rules[index];
    }
    return NULL;
}

uint16_t keyserve_same_change(const keyserve *driver, const keyserve_address *address) {
    keybook_fact facts;
    secrets_key_rc looked;
    if (memcmp(address->run, driver->run, sizeof driver->run) != 0) return KEYSERVE_CONFLICT;
    looked = secrets_key_facts(driver->config.store, address->number, &facts);
    if (looked == SECRETS_KEY_E_ABSENT) return address->change == 0 ? 0 : KEYSERVE_CONFLICT;
    if (looked != SECRETS_KEY_OK) return KEYSERVE_UNAVAILABLE;
    return facts.change == address->change ? 0 : KEYSERVE_CONFLICT;
}

static uint16_t keyserve_store_status(secrets_key_rc result) {
    switch (result) {
    case SECRETS_KEY_OK:
        return 0;
    case SECRETS_KEY_E_RULE:
        return KEYSERVE_NOT_FOUND;
    case SECRETS_KEY_E_FORM:
        return KEYSERVE_WRONG_FORM;
    case SECRETS_KEY_E_TWIN:
        return KEYSERVE_TWIN;
    case SECRETS_KEY_E_SAME:
    case SECRETS_KEY_E_ABSENT:
        return KEYSERVE_CONFLICT;
    default:
        return KEYSERVE_UNAVAILABLE;
    }
}

static bool keyserve_event_fits(void *context, const keybook_fact *facts) {
    const keyserve_passage *passage = context;
    keyserve_news news;
    return keyserve_news_of(facts, passage->number, passage->action, &news) && keyserve_prepare(passage->driver, &news);
}

static void keyserve_say_stored(keyserve *driver, uint32_t number, secrets_key_rc result, const char *done) {
    if (result == SECRETS_KEY_OK) keyserve_say(driver, number, false, done);
    if (result == SECRETS_KEY_E_GATE) keyserve_say(driver, number, true, "not changed: the event is not valid");
    if (result == SECRETS_KEY_E_FILE) keyserve_say(driver, number, true, "not changed: the key store cannot be written");
    if (result == SECRETS_KEY_E_UNSURE) keyserve_say(driver, number, true, "not known whether it was written: out of use until the next start");
}

static uint16_t keyserve_store_change(keyserve *driver, keyserve_slot *slot, int64_t now_utc) {
    const keyserve_deed *deed = &KEYSERVE_DEEDS[slot->address.route];
    keyserve_passage passage = {.driver = driver, .number = slot->address.number, .action = deed->action};
    secrets_gate gate = {.context = &passage, .passes = keyserve_event_fits};
    secrets_change change = {.kind = deed->kind, .number = slot->address.number, .value = {NULL, 0}, .person = slot->person,
                             .seconds = (uint64_t)now_utc};
    keybook_fact facts;
    secrets_key_rc result;
    if (deed->kind == SECRETS_KEY_SET) change.value = (core_str_t){.ptr = slot->body, .len = slot->received};
    result = secrets_key_change_if(driver->config.store, &change, &gate, &facts);
    keyserve_say_stored(driver, slot->address.number, result, deed->done);
    slot->unsure = result == SECRETS_KEY_E_UNSURE;
    if (result != SECRETS_KEY_OK) return keyserve_store_status(result);
    keyserve_rate_changed(driver, slot->person);
    slot->logged = keyserve_tell_prepared(driver);
    if (!slot->logged) keyserve_say(driver, slot->address.number, true, "changed, but the log did not take the event");
    return 0;
}

static uint16_t keyserve_commit_status(keyserve *driver, keyserve_slot *slot) {
    const keyserve_asks *asks = &driver->config.asks;
    int64_t now_utc = 0;
    uint16_t status;
    if (asks->ops->owner(asks->context, (core_str_t){.ptr = slot->email, .len = slot->email_len}) != slot->person) return KEYSERVE_FORBIDDEN;
    if (!keyserve_rate_allows(driver, slot->person)) return KEYSERVE_TOO_MANY;
    if (!keyserve_ready(driver) || !keyserve_wall(driver, &now_utc)) return KEYSERVE_UNAVAILABLE;
    status = keyserve_same_change(driver, &slot->address);
    return status == 0 ? keyserve_store_change(driver, slot, now_utc) : status;
}

void keyserve_commit(keyserve *driver, uint32_t index) {
    keyserve_slot *slot = &driver->slots[index];
    uint16_t status = keyserve_commit_status(driver, slot);
    keyserve_wipe(slot->body, sizeof slot->body);
    if (status == 0) {
        keyserve_answer(driver, index);
        return;
    }
    if (status != KEYSERVE_TOO_MANY) keyserve_rate_refused(driver, slot->person);
    keyserve_refuse(driver, index, status);
}

void keyserve_begin_body(keyserve *driver, uint32_t index, size_t head_bytes) {
    keyserve_slot *slot = &driver->slots[index];
    size_t early = slot->head_len - head_bytes;
    if (early > slot->body_len) {
        keyserve_rate_refused(driver, slot->person);
        keyserve_refuse(driver, index, KEYSERVE_BAD_REQUEST);
        return;
    }
    if (early > 0) memcpy(slot->body, slot->head + head_bytes, early);
    keyserve_wipe(slot->head, sizeof slot->head);
    slot->received = early;
    slot->phase = KEYSERVE_BODY;
    slot->deadline_ms = keyserve_later(keyserve_now(driver), KEYSERVE_BODY_MS);
}

void keyserve_read_body(keyserve *driver, uint32_t index) {
    keyserve_slot *slot = &driver->slots[index];
    while (slot->received < slot->body_len) {
        size_t got = 0;
        size_t room = slot->body_len - slot->received;
        plis_rc_t received = plis_recv(driver->config.listener, index, (plis_room_t){slot->body + slot->received, room}, &got);
        if (received == PLIS_AGAIN) return;
        if (received != PLIS_OK || got == 0 || got > room) {
            keyserve_close(driver, index);
            return;
        }
        slot->received += got;
    }
    keyserve_commit(driver, index);
}
