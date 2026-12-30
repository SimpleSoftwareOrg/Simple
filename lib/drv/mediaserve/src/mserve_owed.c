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
    mserve_owed_arm(driver, mserve_now(driver));
    if (place == driver->owed_count) {
        driver->owed[place].failed = false;
        driver->owed[place].uncertain = false;
        memcpy(driver->owed[place].hash, hash, UPLOAD_HASH_BYTES);
        driver->owed_count++;
    }
    driver->owed[place].failed = driver->owed[place].failed || left == MSERVE_LEFT_ON_DISK;
    driver->owed[place].uncertain = driver->owed[place].uncertain || left == MSERVE_LEFT_UNKNOWN;
    return true;
}

void mserve_owed_pass(mserve *driver) {
    uint32_t left = 0;
    for (uint32_t index = 0; index < driver->owed_count; index++) {
        mserve_file file = driver->owed[index];
        mserve_left state = mserve_let_go(driver, file.hash, file.uncertain);
        if (state == MSERVE_NOTHING_LEFT) continue;
        file.failed = file.failed || state == MSERVE_LEFT_ON_DISK;
        file.uncertain = file.uncertain || state == MSERVE_LEFT_UNKNOWN;
        driver->owed[left] = file;
        left++;
    }
    driver->owed_count = left;
}

uint32_t mserve_owed_files(const mserve *driver) {
    uint32_t files = 0;
    for (uint32_t index = 0; index < driver->owed_count; index++) {
        files += driver->owed[index].failed || driver->owed[index].uncertain ? 1u : 0u;
    }
    return files;
}
