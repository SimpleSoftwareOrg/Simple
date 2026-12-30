#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/mediaserve/src/mserve_internal.h"

static uint32_t place_of(const mserve *driver, const unsigned char *hash) {
    uint32_t place = 0;
    while (place < driver->owed_count && memcmp(driver->owed[place].hash, hash, UPLOAD_HASH_BYTES) != 0) place++;
    return place;
}

bool mserve_owe(mserve *driver, const unsigned char *hash, mserve_left left) {
    const uint32_t place = place_of(driver, hash);
    if (place == MSERVE_OWED) return false;
    if (driver->owed_count == 0) {
        driver->owed_at = 0;
        driver->owed_again_ms = mserve_later(mserve_now(driver), MSERVE_AGAIN_MS);
    }
    if (place == driver->owed_count) {
        driver->owed[place].failed = false;
        memcpy(driver->owed[place].hash, hash, UPLOAD_HASH_BYTES);
        driver->owed_count++;
    }
    driver->owed[place].failed = driver->owed[place].failed || left == MSERVE_LEFT_ON_DISK;
    return true;
}

bool mserve_owed_due(const mserve *driver, uint64_t now) {
    return driver->owed_count > 0 && now >= driver->owed_again_ms;
}

void mserve_owed_on(mserve *driver, uint64_t now) {
    mserve_file *file;
    mserve_left left;
    if (!mserve_owed_due(driver, now)) return;
    if (driver->owed_at >= driver->owed_count) {
        driver->owed_at = 0;
        driver->owed_again_ms = mserve_later(now, MSERVE_AGAIN_MS);
        return;
    }
    file = &driver->owed[driver->owed_at];
    left = mserve_let_go(driver, file->hash);
    if (left == MSERVE_NOTHING_LEFT) {
        driver->owed_count--;
        *file = driver->owed[driver->owed_count];
        return;
    }
    file->failed = file->failed || left == MSERVE_LEFT_ON_DISK;
    driver->owed_at++;
}

uint32_t mserve_owed_files(const mserve *driver) {
    uint32_t files = 0;
    for (uint32_t index = 0; index < driver->owed_count; index++) files += driver->owed[index].failed ? 1u : 0u;
    return files;
}
