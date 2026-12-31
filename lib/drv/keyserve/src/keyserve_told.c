#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/keyserve/src/keyserve_internal.h"

bool keyserve_news_of(const keybook_fact *facts, uint32_t number, keyserve_action action, keyserve_news *news) {
    memset(news, 0, sizeof *news);
    if (facts->change == 0 || !keyserve_fits(facts->change, &news->change)) return false;
    if (!keyserve_fits(facts->person, &news->person)) return false;
    if (facts->seconds == 0 || facts->seconds > INT64_MAX) return false;
    news->at_utc = (int64_t)facts->seconds;
    news->number = number;
    news->action = action;
    news->is_set = facts->set;
    news->has_previous = facts->set && facts->has_previous;
    if (facts->set) memcpy(news->fingerprint, facts->fingerprint, sizeof news->fingerprint);
    return true;
}

static bool keyserve_event_valid(const keyserve *driver, uint16_t kind, const unsigned char *bytes, uint32_t len) {
    const keyserve_events *events = &driver->config.events;
    return len > 0 && len <= KEYSERVE_EVENT_BYTES && events->ops->valid(kind, bytes, len);
}

static bool keyserve_push(keyserve *driver, uint16_t kind, const unsigned char *bytes, uint32_t len) {
    evhost_input input = {.system = driver->config.events.system, .kind = kind, .len = len, .payload = bytes};
    if (!keyserve_event_valid(driver, kind, bytes, len) || drv_inlet_holding(&driver->inlet)) return false;
    return drv_inlet_push(&driver->inlet, &input) != DRV_STOPPED;
}

bool keyserve_prepare(keyserve *driver, const keyserve_news *news) {
    const keyserve_events *events = &driver->config.events;
    memset(driver->event, 0, sizeof driver->event);
    driver->event_len = events->ops->changed(news, driver->event, sizeof driver->event);
    return keyserve_event_valid(driver, events->changed_kind, driver->event, driver->event_len);
}

bool keyserve_tell_prepared(keyserve *driver) {
    return keyserve_push(driver, driver->config.events.changed_kind, driver->event, driver->event_len);
}

bool keyserve_tell(keyserve *driver, const keyserve_news *news) {
    return keyserve_prepare(driver, news) && keyserve_tell_prepared(driver);
}

bool keyserve_tell_page(keyserve *driver) {
    const keyserve_events *events = &driver->config.events;
    unsigned char bytes[KEYSERVE_EVENT_BYTES];
    core_str_t address = {.ptr = driver->address, .len = driver->address_len};
    uint32_t len;
    memset(bytes, 0, sizeof bytes);
    len = events->ops->page(address, bytes, sizeof bytes);
    return keyserve_push(driver, events->page_kind, bytes, len);
}
