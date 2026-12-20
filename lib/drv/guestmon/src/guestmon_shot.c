#include <string.h>

#include "lib/drv/guestmon/src/guestmon_internal.h"

void guestmon_remove_shot(guestmon *driver, const char *shot_name) {
    core_str_t name = {shot_name, GUESTMON_SHOT_NAME_BYTES};
    ports_kfs_t shots = driver->config.shots;
    (void)shots.ops->remove(shots.ctx, name);
}

static void guestmon_store_shot(guestmon *driver, size_t byte_len) {
    const guestmon_kinds *kinds = &driver->config.kinds;
    guestmon_shot_done done;
    blobs_put_request put = {.system = kinds->system, .kind = kinds->blob_stored_kind, .source = IO_SOURCE_DRIVER,
                             .stream = driver->flight.cmd_id, .bytes = driver->shot_buf, .len = byte_len};
    if (byte_len > GUESTMON_SHOT_MAX_BYTES) {
        guestmon_push_failed(driver, driver->flight.request_num, driver->flight.cmd_id, GUESTMON_FAIL_TOO_LARGE);
        return;
    }
    memset(&done, 0, sizeof done);
    if (!blobs_put(driver->config.blob_store, &put, done.hash)) {
        guestmon_push_failed(driver, driver->flight.request_num, driver->flight.cmd_id, GUESTMON_FAIL_BLOB);
        return;
    }
    done.request_num = driver->flight.request_num;
    done.cmd_id = driver->flight.cmd_id;
    done.byte_len = byte_len & UINT32_MAX;
    guestmon_push_shot_done(driver, &done);
}

void guestmon_finish_shot(guestmon *driver) {
    ports_kfs_t shots = driver->config.shots;
    core_str_t name = {driver->flight.shot_name, GUESTMON_SHOT_NAME_BYTES};
    size_t got = 0u;
    ports_kfs_err_t status = shots.ops->read_all(shots.ctx, name, driver->shot_buf, GUESTMON_SHOT_MAX_BYTES, &got);
    if (status != PORTS_KFS_E_NOT_FOUND)
        guestmon_remove_shot(driver, driver->flight.shot_name);
    if (status == PORTS_KFS_E_TOO_BIG)
        guestmon_push_failed(driver, driver->flight.request_num, driver->flight.cmd_id, GUESTMON_FAIL_TOO_LARGE);
    else if (status == PORTS_KFS_E_NOT_FOUND)
        guestmon_push_failed(driver, driver->flight.request_num, driver->flight.cmd_id, GUESTMON_FAIL_NO_FILE);
    else if (status != PORTS_KFS_OK || got == 0u || got > GUESTMON_SHOT_MAX_BYTES)
        guestmon_push_failed(driver, driver->flight.request_num, driver->flight.cmd_id, GUESTMON_FAIL_BLOB);
    else
        guestmon_store_shot(driver, got);
}
