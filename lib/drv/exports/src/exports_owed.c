#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/exports/src/exports_internal.h"

enum { REMOVE_AGAIN_MS = 60000 };

static uint64_t now_of(const exports *driver) {
    ports_clock_t mono = driver->config.mono;
    return mono.ops->now_ms(mono.ctx);
}

static void wait_from_now(exports *driver) {
    uint64_t now = now_of(driver);
    driver->owed_again_ms = now > UINT64_MAX - REMOVE_AGAIN_MS ? UINT64_MAX : now + REMOVE_AGAIN_MS;
}

static uint32_t place_of(const exports *driver, const uint8_t *hash) {
    uint32_t place = 0;
    while (place < driver->owed_count && memcmp(driver->owed[place].hash, hash, EXPORT_HASH_BYTES) != 0) place++;
    return place;
}

void exports_keep(exports *driver, const uint8_t *hash) {
    uint32_t place = place_of(driver, hash);
    if (place == driver->owed_count) return;
    driver->owed_count--;
    driver->owed[place] = driver->owed[driver->owed_count];
}

void exports_remove(exports *driver, const uint8_t *hash) {
    if (media_drop(driver->config.store, hash) == MEDIA_OK) {
        exports_keep(driver, hash);
        return;
    }
    if (place_of(driver, hash) < driver->owed_count) return;
    if (driver->owed_count == EXPORTS_OWED) {
        driver->unlisted++;
        return;
    }
    if (driver->owed_count == 0) wait_from_now(driver);
    memcpy(driver->owed[driver->owed_count].hash, hash, EXPORT_HASH_BYTES);
    driver->owed_count++;
}

static void remove_owed(exports *driver) {
    uint32_t left = 0;
    for (uint32_t index = 0; index < driver->owed_count; index++) {
        exports_file file = driver->owed[index];
        if (media_drop(driver->config.store, file.hash) == MEDIA_OK) continue;
        driver->owed[left] = file;
        left++;
    }
    driver->owed_count = left;
    wait_from_now(driver);
}

bool exports_writable(exports *driver) {
    if (!driver->usable) return false;
    if (driver->owed_count > 0) remove_owed(driver);
    return driver->owed_count < EXPORTS_OWED && driver->unlisted == 0;
}

uint32_t exports_owed_wait(const exports *driver) {
    uint64_t now;
    uint64_t left;
    if (driver->owed_count == 0) return UINT32_MAX;
    now = now_of(driver);
    left = now < driver->owed_again_ms ? driver->owed_again_ms - now : 0;
    return left < REMOVE_AGAIN_MS ? left & UINT32_MAX : REMOVE_AGAIN_MS;
}

void exports_owed_turn(exports *driver) {
    if (exports_owed_wait(driver) == 0) remove_owed(driver);
}

uint32_t exports_owed(const exports *driver) {
    return driver->owed_count + driver->unlisted;
}
