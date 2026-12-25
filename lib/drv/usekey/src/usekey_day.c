#include "lib/drv/usekey/src/usekey_internal.h"

void usekey_drop(usekey *key, uint32_t place) {
    bool is_half_sent = key->written != 0 && key->telling == place;
    if (is_half_sent || key->slots[place].state == USEKEY_SENT) usekey_cut(key, USEKEY_NO_GATE);
    usekey_wipe(&key->slots[place], sizeof key->slots[place]);
}

static bool is_near(const usekey_slot *slot, uint32_t day, int64_t second) {
    if (slot->state == USEKEY_EMPTY) return false;
    if (slot->day + 1u == day) return second < USEKEY_OLD_S;
    return slot->day == day + 1u && second >= USEKEY_DAY_S - USEKEY_OLD_S;
}

static bool make(usekey *key, uint32_t place) {
    usekey_slot *slot = &key->slots[place];
    ports_random_t random = key->settings.random;
    if (slot->state != USEKEY_EMPTY && slot->day == key->day) return true;
    usekey_drop(key, place);
    if (random.ops->fill(random.ctx, slot->key, sizeof slot->key) != PORTS_RANDOM_OK) {
        usekey_drop(key, place);
        usekey_tell_why(key, USEKEY_NO_RANDOM);
        return false;
    }
    slot->day = key->day;
    slot->state = USEKEY_MADE;
    return true;
}

static void forget(usekey *key) {
    for (uint32_t place = 0; place < USEKEY_SLOTS; place++) usekey_drop(key, place);
    usekey_tell_why(key, USEKEY_NO_TIME);
}

void usekey_set_day(usekey *key, int64_t utc_s) {
    uint32_t other = 0;
    key->has_day = false;
    if (utc_s < 0 || utc_s / USEKEY_DAY_S > USEMARK_DAY_LAST) {
        forget(key);
        return;
    }
    key->day = (utc_s / USEKEY_DAY_S) & UINT32_MAX;
    other = (key->day + 1u) % USEKEY_SLOTS;
    if (!is_near(&key->slots[other], key->day, utc_s % USEKEY_DAY_S)) usekey_drop(key, other);
    key->has_day = make(key, key->day % USEKEY_SLOTS);
}
