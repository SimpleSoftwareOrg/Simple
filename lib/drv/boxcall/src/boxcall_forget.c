#include "lib/drv/boxcall/src/boxcall_parts.h"
#include "lib/fmt/boxorder/boxorder.h"

static const boxorder_file boxcall_kept[] = {BOXORDER_ORDER, BOXORDER_OUTPUT, BOXORDER_ERRORS, BOXORDER_STOP, BOXORDER_HOLD};

static boxcall_forgotten boxcall_may_forget(boxcall *call, const attemptfile_key *key) {
    attemptfile_end end;
    boxcall_fact closed = boxcall_is_closed(call, key);
    boxcall_fact ended = boxcall_ended(call, key, &end);
    if (closed != BOXCALL_YES) {
        return closed == BOXCALL_NO ? BOXCALL_OPEN : BOXCALL_FAILED;
    }
    if (ended == BOXCALL_NO && boxcall_started(call, key) != BOXCALL_NO) {
        return BOXCALL_NO_END;
    }
    return ended == BOXCALL_UNSURE ? BOXCALL_FAILED : BOXCALL_GONE;
}

static boxcall_forgotten boxcall_remove(const boxcall *call, const attemptfile_key *key) {
    char name[BOXORDER_NAME_BYTES];
    for (size_t place = 0; place < sizeof boxcall_kept / sizeof boxcall_kept[0]; place++) {
        ports_kfs_err_t result = PORTS_KFS_E_NAME;
        if (boxorder_name(name, key, boxcall_kept[place])) {
            result = call->files.ops->remove(call->files.ctx, core_str_from_cstr(name));
        }
        if (result != PORTS_KFS_OK && result != PORTS_KFS_E_NOT_FOUND) {
            return BOXCALL_FAILED;
        }
    }
    return BOXCALL_GONE;
}

boxcall_forgotten boxcall_forget(boxcall *call, const attemptfile_key *key) {
    boxcall_forgotten result;
    boxcall_fact is_free = boxcall_take(call, key);
    if (is_free != BOXCALL_YES) {
        return is_free == BOXCALL_NO ? BOXCALL_HELD : BOXCALL_FAILED;
    }
    result = boxcall_may_forget(call, key);
    if (result == BOXCALL_GONE) {
        result = boxcall_remove(call, key);
    }
    boxcall_release(call);
    return result;
}
