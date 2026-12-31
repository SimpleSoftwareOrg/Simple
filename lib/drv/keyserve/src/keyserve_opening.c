#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/keyserve/src/keyserve_internal.h"

typedef enum keyserve_step { KEYSERVE_STEP_NEXT = 0, KEYSERVE_STEP_STAY = 1, KEYSERVE_STEP_TURN = 2 } keyserve_step;

static keyserve_step keyserve_find(keyserve *driver, uint32_t number, const keybook_fact *facts) {
    keyserve_news news;
    if (!keyserve_news_of(facts, number, KEYSERVE_ACTION_FOUND_AT_START, &news) || !keyserve_tell(driver, &news)) {
        keyserve_say(driver, number, true, "found at start, but the event was not taken");
        return KEYSERVE_STEP_NEXT;
    }
    keyserve_say(driver, number, false, "found at start");
    return KEYSERVE_STEP_TURN;
}

static keyserve_step keyserve_miss(keyserve *driver, uint32_t number, bool again) {
    keyserve_news news = {.number = number, .action = KEYSERVE_ACTION_MISSING_AT_START};
    if (!keyserve_wall(driver, &news.at_utc)) return KEYSERVE_STEP_STAY;
    if (!keyserve_tell(driver, &news)) {
        keyserve_say(driver, number, true, "missing at start, but the event was not taken");
        return KEYSERVE_STEP_NEXT;
    }
    keyserve_say(driver, number, false, "missing at start");
    driver->opening.missing_told = again;
    return again ? KEYSERVE_STEP_STAY : KEYSERVE_STEP_TURN;
}

static keyserve_step keyserve_compare(keyserve *driver, uint32_t number) {
    const keyserve_asks *asks = &driver->config.asks;
    keybook_fact facts;
    secrets_key_rc looked = secrets_key_facts(driver->config.store, number, &facts);
    uint64_t known = driver->opening.missing_told ? 0 : asks->ops->known(asks->context, number);
    bool stored = looked == SECRETS_KEY_OK;
    if (looked != SECRETS_KEY_OK && looked != SECRETS_KEY_E_ABSENT) {
        keyserve_say(driver, 0, true, "no key was compared: the key store cannot be read");
        driver->opening.cursor = driver->config.rule_count - 1u;
        return KEYSERVE_STEP_NEXT;
    }
    if (known == (stored ? facts.change : 0)) return KEYSERVE_STEP_NEXT;
    if (!stored || facts.change < known) return keyserve_miss(driver, number, stored);
    return keyserve_find(driver, number, &facts);
}

static bool keyserve_page_known(const keyserve *driver) {
    const keyserve_asks *asks = &driver->config.asks;
    return core_str_eq(asks->ops->page(asks->context), (core_str_t){.ptr = driver->address, .len = driver->address_len});
}

static void keyserve_keys_step(keyserve *driver) {
    keyserve_opening *opening = &driver->opening;
    keyserve_step step = KEYSERVE_STEP_NEXT;
    while (step == KEYSERVE_STEP_NEXT && opening->cursor < driver->config.rule_count) {
        step = keyserve_compare(driver, driver->config.rules[opening->cursor].number);
        if (step == KEYSERVE_STEP_STAY) return;
        opening->missing_told = false;
        opening->cursor++;
    }
}

void keyserve_open_step(keyserve *driver) {
    keyserve_opening *opening = &driver->opening;
    bool compared = opening->cursor == driver->config.rule_count;
    if (opening->settled || driver->low_space || drv_inlet_holding(&driver->inlet)) return;
    if (!compared) {
        keyserve_keys_step(driver);
        return;
    }
    if (!keyserve_page_known(driver) && !keyserve_tell_page(driver)) keyserve_say(driver, 0, true, "the page's address was not taken");
    opening->settled = true;
}
