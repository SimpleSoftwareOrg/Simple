#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/boxkeep/src/boxkeep_parts.h"
#include "lib/fmt/sha256/sha256.h"

static const char boxkeep_closed_name[] = "closed";

static bool boxkeep_names(boxkeep *keep) {
    for (boxorder_file file = BOXORDER_ORDER; file <= BOXORDER_STOP; file++) {
        if (!boxorder_name(keep->names[file], &keep->key, file)) {
            return false;
        }
    }
    return attemptfile_name_write(keep->records[ATTEMPTFILE_SPEC], &keep->key, ATTEMPTFILE_SPEC)
        && attemptfile_name_write(keep->records[ATTEMPTFILE_STARTED], &keep->key, ATTEMPTFILE_STARTED)
        && attemptfile_name_write(keep->records[ATTEMPTFILE_END], &keep->key, ATTEMPTFILE_END);
}

static bool boxkeep_init(boxkeep *keep, const boxkeep_config *config, const attemptfile_key *key) {
    if (keep == NULL) {
        return false;
    }
    memset(keep, 0, sizeof *keep);
    if (config == NULL || key == NULL || config->files.ops == NULL || config->lock.ops == NULL || config->clock.ops == NULL) {
        return false;
    }
    keep->config = *config;
    keep->key = *key;
    return pproc_init(&keep->program, config->sys, config->sys_ctx)
        && pproc_init(&keep->clear.command, config->sys, config->sys_ctx) && boxkeep_names(keep);
}

static boxkeep_rc boxkeep_lock(boxkeep *keep) {
    const ports_lock_t *lock = &keep->config.lock;
    core_buf_t path;
    ports_lock_err_t result;
    if (!core_buf_init(&path, keep->scratch, sizeof keep->scratch)) {
        return BOXKEEP_LOCK_FAILED;
    }
    core_buf_put_str(&path, keep->config.lock_folder);
    core_buf_put_char(&path, '/');
    core_buf_put_str(&path, core_str_from_cstr(keep->names[BOXORDER_HOLD]));
    if (core_buf_overflow(&path)) {
        return BOXKEEP_LOCK_FAILED;
    }
    result = lock->ops->acquire(lock->ctx, core_buf_str(&path), boxkeep_now(keep) + keep->config.lock_wait_ms);
    if (result == PORTS_LOCK_E_BUSY) {
        return BOXKEEP_LOCK_BUSY;
    }
    return result == PORTS_LOCK_OK ? BOXKEEP_RUNS : BOXKEEP_LOCK_FAILED;
}

static boxkeep_rc boxkeep_check_closed(boxkeep *keep) {
    core_str_t text;
    ports_kfs_err_t result = boxkeep_load(keep, boxkeep_closed_name, &text);
    if (result == PORTS_KFS_E_NOT_FOUND) {
        return BOXKEEP_RUNS;
    }
    if (result != PORTS_KFS_OK || !attemptfile_closed_read(text, &keep->closed_keys)) {
        return BOXKEEP_UNREADABLE;
    }
    return attemptfile_is_closed(&keep->closed_keys, &keep->key) ? BOXKEEP_KEY_CLOSED : BOXKEEP_RUNS;
}

static boxkeep_rc boxkeep_check_unused(const boxkeep *keep) {
    static const boxkeep_rc codes[] = {BOXKEEP_HAS_END, BOXKEEP_HAS_STARTED, BOXKEEP_HAS_STOP};
    const char *const names[] = {keep->records[ATTEMPTFILE_END], keep->records[ATTEMPTFILE_STARTED], keep->names[BOXORDER_STOP]};
    for (size_t place = 0; place < sizeof codes / sizeof codes[0]; place++) {
        boxkeep_presence presence = boxkeep_look(keep, names[place]);
        if (presence != BOXKEEP_ABSENT) {
            return presence == BOXKEEP_PRESENT ? codes[place] : BOXKEEP_UNREADABLE;
        }
    }
    return BOXKEEP_RUNS;
}

boxkeep_rc boxkeep_check_order(boxkeep *keep) {
    attemptfile_spec spec;
    uint8_t digest[SHA256_BYTES];
    core_str_t text;
    if (boxkeep_load(keep, keep->records[ATTEMPTFILE_SPEC], &text) != PORTS_KFS_OK || !attemptfile_spec_read(text, &spec)
        || memcmp(&spec.key, &keep->key, sizeof spec.key) != 0) {
        return BOXKEEP_NO_SPEC;
    }
    keep->wall_limit_ms = spec.wall_limit_ms;
    if (boxkeep_load(keep, keep->names[BOXORDER_ORDER], &text) != PORTS_KFS_OK || !sha256_of(text.ptr, text.len, digest)
        || memcmp(digest, spec.spec_digest, sizeof digest) != 0) {
        return BOXKEEP_OTHER_ORDER;
    }
    return boxorder_read(&keep->order, keep->order_store, text) ? BOXKEEP_RUNS : BOXKEEP_BAD_ORDER;
}

static boxkeep_rc boxkeep_check(boxkeep *keep) {
    boxkeep_rc result = boxkeep_check_closed(keep);
    if (result == BOXKEEP_RUNS) {
        result = boxkeep_check_unused(keep);
    }
    return result == BOXKEEP_RUNS ? boxkeep_check_order(keep) : result;
}

bool boxkeep_open_output(boxkeep *keep) {
    const boxkeep_config *config = &keep->config;
    const boxout_config output = {config->files,
                                  {core_str_from_cstr(keep->names[BOXORDER_OUTPUT]), core_str_from_cstr(keep->names[BOXORDER_ERRORS])},
                                  {config->limits[BOXOUT_OUTPUT], config->limits[BOXOUT_ERRORS]},
                                  config->output_wait_ms};
    return boxout_init(&keep->out, &output);
}

static boxkeep_rc boxkeep_mark(boxkeep *keep) {
    const attemptfile_started started = {keep->key, keep->config.boot};
    uint8_t bytes[ATTEMPTFILE_STARTED_BYTES];
    if (!boxkeep_open_output(keep)) {
        return BOXKEEP_UNREADABLE;
    }
    if (!attemptfile_started_write(bytes, &started) || !boxkeep_store(keep, keep->records[ATTEMPTFILE_STARTED], bytes, sizeof bytes)) {
        return BOXKEEP_NOT_WRITTEN;
    }
    boxkeep_limit_begin(keep);
    return BOXKEEP_RUNS;
}

boxkeep_rc boxkeep_take(boxkeep *keep, const boxkeep_config *config, const attemptfile_key *key) {
    return boxkeep_init(keep, config, key) ? boxkeep_lock(keep) : BOXKEEP_WRONG_CALL;
}

boxkeep_rc boxkeep_begin(boxkeep *keep, const boxkeep_config *config, const attemptfile_key *key) {
    boxkeep_rc result = boxkeep_take(keep, config, key);
    if (result != BOXKEEP_RUNS) {
        return result;
    }
    result = boxkeep_check(keep);
    if (result == BOXKEEP_RUNS) {
        result = boxkeep_mark(keep);
    }
    if (result != BOXKEEP_RUNS) {
        boxkeep_release(keep);
        return result;
    }
    boxkeep_launch(keep);
    return BOXKEEP_RUNS;
}
