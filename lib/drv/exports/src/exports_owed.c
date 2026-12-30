#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/exports/src/exports_internal.h"

enum { REMOVE_AGAIN_MS = 60000 };

static uint64_t now_of(const exports *driver) {
    ports_clock_t mono = driver->config.mono;
    return mono.ops->now_ms(mono.ctx);
}

static void wait_from_now(exports *driver) {
    driver->owed_at_ms = now_of(driver);
}

static uint32_t place_of(const exports *driver, const uint8_t *hash) {
    uint32_t place = 0;
    while (place < driver->owed_count && memcmp(driver->owed[place].hash, hash, EXPORT_HASH_BYTES) != 0) place++;
    return place;
}

void exports_empty(exports *driver) {
    driver->usable = driver->config.store->ready && media_clear(driver->config.store) == MEDIA_OK;
    if (driver->usable) driver->sweep_owed = false;
    wait_from_now(driver);
}

static bool to_empty(const exports *driver) {
    return !driver->usable && driver->config.store->ready;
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
        driver->beyond = true;
        return;
    }
    if (driver->owed_count == 0) wait_from_now(driver);
    memcpy(driver->owed[driver->owed_count].hash, hash, EXPORT_HASH_BYTES);
    driver->owed_count++;
}

static bool owes(const exports *driver) {
    return driver->owed_count > 0 || driver->beyond || driver->sweep_owed;
}

void exports_sweep_owe(exports *driver) {
    if (!owes(driver)) wait_from_now(driver);
    driver->sweep_owed = true;
}

static void remove_owed(exports *driver) {
    uint32_t left = 0;
    bool sure;
    for (uint32_t index = 0; index < driver->owed_count; index++) {
        exports_file file = driver->owed[index];
        if (media_erase(driver->config.store, file.hash) == MEDIA_OK) continue;
        driver->owed[left] = file;
        left++;
    }
    driver->owed_count = left;
    if (driver->sweep_owed) {
        sure = media_sweep(driver->config.store, NULL, 0) == MEDIA_OK;
        if (sure) driver->sweep_owed = false;
    } else {
        sure = media_sure(driver->config.store) == MEDIA_OK;
    }
    if (driver->beyond && left == 0) driver->beyond = !(sure && driver->config.store->used.files == 0);
    wait_from_now(driver);
}

bool exports_writable(exports *driver) {
    if (!driver->usable) return false;
    if (owes(driver)) {
        remove_owed(driver);
    } else if (media_sure(driver->config.store) != MEDIA_OK) {
        return false;
    }
    return driver->owed_count < EXPORTS_OWED && !driver->beyond && !driver->config.store->uncounted;
}

uint32_t exports_owed_wait(const exports *driver) {
    uint64_t now;
    uint64_t elapsed;
    if (!owes(driver) && !to_empty(driver)) return UINT32_MAX;
    now = now_of(driver);
    elapsed = now >= driver->owed_at_ms ? now - driver->owed_at_ms : 0;
    return elapsed >= REMOVE_AGAIN_MS ? 0 : (REMOVE_AGAIN_MS - elapsed) & UINT32_MAX;
}

void exports_owed_turn(exports *driver) {
    uint64_t now;
    if (!owes(driver) && !to_empty(driver)) return;
    now = now_of(driver);
    if (now < driver->owed_at_ms) driver->owed_at_ms = now;
    if (now - driver->owed_at_ms < REMOVE_AGAIN_MS) return;
    if (to_empty(driver)) {
        exports_empty(driver);
    } else {
        remove_owed(driver);
    }
}

static uint32_t files_to_empty(const media_store *store) {
    if (store->used.files == 0) return 1u;
    return core_at_most_u32(store->used.files, UINT32_MAX);
}

uint32_t exports_owed(const exports *driver) {
    uint32_t files;
    if (!driver->ready) return 0;
    if (to_empty(driver)) return files_to_empty(driver->config.store);
    files = driver->owed_count + (driver->beyond ? 1u : 0u);
    return files == 0 && driver->sweep_owed ? 1u : files;
}
