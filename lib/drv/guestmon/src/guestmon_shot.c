#include <string.h>

#include "lib/drv/guestmon/src/guestmon_internal.h"
#include "lib/fmt/pngrows/pngrows.h"

void guestmon_remove_shot(guestmon *driver, const char *shot_name) {
    core_str_t name = {shot_name, GUESTMON_SHOT_NAME_BYTES};
    ports_kfs_t shots = driver->config.shots;
    (void)shots.ops->remove(shots.ctx, name);
}

static void guestmon_refuse_shot(guestmon *driver, uint8_t reason) {
    guestmon_push_failed(driver, driver->flight.request_num, driver->flight.cmd_id, reason);
}

static bool guestmon_is_picture(const guestmon *driver, size_t byte_len) {
    pngrows_info_t info = {0};
    if (pngrows_info(driver->shot_buf, byte_len, &info) != PNGROWS_OK) {
        return false;
    }
    return info.width == driver->config.shot_width && info.height == driver->config.shot_height;
}

static uint8_t guestmon_shot_refusal(ports_foreign_err status) {
    if (status == PORTS_FOREIGN_E_TOO_BIG) {
        return GUESTMON_FAIL_TOO_LARGE;
    }
    if (status == PORTS_FOREIGN_E_NOT_FOUND) {
        return GUESTMON_FAIL_NO_FILE;
    }
    return status == PORTS_FOREIGN_E_NOT_PLAIN ? GUESTMON_FAIL_NOT_PICTURE : GUESTMON_FAIL_BLOB;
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
    ports_foreign reader = driver->config.shots_reader;
    core_str_t name = {driver->flight.shot_name, GUESTMON_SHOT_NAME_BYTES};
    ports_foreign_room room = {.bytes = driver->shot_buf, .cap = GUESTMON_SHOT_MAX_BYTES};
    ports_foreign_err status = reader.ops->read_once(reader.context, name, &room);
    if (status != PORTS_FOREIGN_E_NOT_FOUND) {
        guestmon_remove_shot(driver, driver->flight.shot_name);
    }
    if (status != PORTS_FOREIGN_OK) {
        guestmon_refuse_shot(driver, guestmon_shot_refusal(status));
    } else if (room.len == 0u || room.len > GUESTMON_SHOT_MAX_BYTES) {
        guestmon_refuse_shot(driver, GUESTMON_FAIL_BLOB);
    } else if (!guestmon_is_picture(driver, room.len)) {
        guestmon_refuse_shot(driver, GUESTMON_FAIL_NOT_PICTURE);
    } else {
        guestmon_store_shot(driver, room.len);
    }
}
