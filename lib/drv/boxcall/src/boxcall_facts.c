#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/boxcall/src/boxcall_parts.h"
#include "lib/fmt/boxorder/boxorder.h"

enum { BOXCALL_PATH_BYTES = 320, BOXCALL_ONE_TRY_MS = 1 };

static ports_kfs_err_t boxcall_load(boxcall *call, const char *name, core_str_t *text) {
    size_t count = 0;
    ports_kfs_err_t result =
        call->files.ops->read_all(call->files.ctx, core_str_from_cstr(name), (ports_room_t){call->scratch, sizeof call->scratch}, &count);
    *text = (core_str_t){call->scratch, result == PORTS_KFS_OK ? count : 0u};
    return result;
}

boxcall_fact boxcall_take(boxcall *call, const attemptfile_key *key) {
    char hold[BOXORDER_NAME_BYTES];
    char bytes[BOXCALL_PATH_BYTES];
    core_buf_t path;
    ports_lock_err_t result;
    if (!boxorder_name(hold, key, BOXORDER_HOLD) || !core_buf_init(&path, bytes, sizeof bytes)) {
        return BOXCALL_UNSURE;
    }
    core_buf_put_str(&path, call->folder);
    core_buf_put_char(&path, '/');
    core_buf_put_str(&path, core_str_from_cstr(hold));
    if (core_buf_overflow(&path)) {
        return BOXCALL_UNSURE;
    }
    result = call->lock.ops->acquire(call->lock.ctx, core_buf_str(&path), BOXCALL_ONE_TRY_MS);
    if (result == PORTS_LOCK_E_BUSY) {
        return BOXCALL_NO;
    }
    return result == PORTS_LOCK_OK ? BOXCALL_YES : BOXCALL_UNSURE;
}

void boxcall_release(const boxcall *call) {
    (void)call->lock.ops->release(call->lock.ctx);
}

boxcall_fact boxcall_is_closed(boxcall *call, const attemptfile_key *key) {
    core_str_t text;
    ports_kfs_err_t result = boxcall_load(call, "closed", &text);
    if (result == PORTS_KFS_E_NOT_FOUND) {
        return BOXCALL_NO;
    }
    if (result != PORTS_KFS_OK || !attemptfile_closed_read(text, &call->closed)) {
        return BOXCALL_UNSURE;
    }
    return attemptfile_is_closed(&call->closed, key) ? BOXCALL_YES : BOXCALL_NO;
}

boxcall_fact boxcall_started(boxcall *call, const attemptfile_key *key) {
    char name[ATTEMPTFILE_NAME_BYTES];
    attemptfile_started started;
    core_str_t text;
    ports_kfs_err_t result;
    if (!attemptfile_name_write(name, key, ATTEMPTFILE_STARTED)) {
        return BOXCALL_UNSURE;
    }
    result = boxcall_load(call, name, &text);
    if (result == PORTS_KFS_E_NOT_FOUND) {
        return BOXCALL_NO;
    }
    return attemptfile_started_read(text, &started) && memcmp(&started.key, key, sizeof *key) == 0 ? BOXCALL_YES : BOXCALL_UNSURE;
}

boxcall_fact boxcall_ended(boxcall *call, const attemptfile_key *key, attemptfile_end *end) {
    char name[ATTEMPTFILE_NAME_BYTES];
    core_str_t text;
    ports_kfs_err_t result;
    if (!attemptfile_name_write(name, key, ATTEMPTFILE_END)) {
        return BOXCALL_UNSURE;
    }
    result = boxcall_load(call, name, &text);
    if (result == PORTS_KFS_E_NOT_FOUND) {
        return BOXCALL_NO;
    }
    return attemptfile_end_read(text, end) && memcmp(&end->key, key, sizeof *key) == 0 ? BOXCALL_YES : BOXCALL_UNSURE;
}
