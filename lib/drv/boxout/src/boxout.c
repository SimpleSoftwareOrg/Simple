#include "lib/drv/boxout/boxout.h"

#include <string.h>

#include "lib/drv/boxout/src/boxout_size.h"

static bool boxout_known(const boxout *out, boxout_stream stream) {
    return out != NULL && out->ready && (stream == BOXOUT_OUTPUT || stream == BOXOUT_ERRORS);
}

static uint64_t boxout_space(const boxout *out, boxout_stream stream) {
    uint64_t kept = out->lanes[stream].written + out->lanes[stream].used;
    return kept < out->config.limits[stream] ? out->config.limits[stream] - kept : 0;
}

static bool boxout_mend(const boxout *out, boxout_stream stream) {
    const ports_kfs_t *files = &out->config.files;
    uint64_t written = out->lanes[stream].written;
    ports_kfs_err_t result = files->ops->truncate(files->ctx, out->config.names[stream], written);
    return result == PORTS_KFS_OK || (result == PORTS_KFS_E_NOT_FOUND && written == 0);
}

static bool boxout_write(boxout *out, boxout_stream stream) {
    const ports_kfs_t *files = &out->config.files;
    boxout_lane *lane = &out->lanes[stream];
    if (lane->used == 0) {
        return true;
    }
    if (lane->torn && !boxout_mend(out, stream)) {
        return false;
    }
    lane->torn = files->ops->append_sync(files->ctx, out->config.names[stream], lane->buffer, lane->used) != PORTS_KFS_OK;
    if (lane->torn) {
        return false;
    }
    lane->written += lane->used;
    lane->used = 0;
    return true;
}

static size_t boxout_store(boxout *out, boxout_stream stream, core_str_t bytes, uint64_t now_ms) {
    boxout_lane *lane = &out->lanes[stream];
    uint64_t space = boxout_space(out, stream);
    size_t count = sizeof lane->buffer - lane->used;
    count = bytes.len < count ? bytes.len : count;
    count = space < count ? (size_t)space : count;
    if (lane->used == 0) {
        lane->oldest_ms = now_ms;
    }
    memcpy(lane->buffer + lane->used, bytes.ptr, count);
    lane->used += count;
    return count;
}

bool boxout_init(boxout *out, const boxout_config *config) {
    if (out == NULL) {
        return false;
    }
    memset(out, 0, sizeof *out);
    if (config == NULL || config->files.ops == NULL || core_str_eq(config->names[BOXOUT_OUTPUT], config->names[BOXOUT_ERRORS])) {
        return false;
    }
    out->config = *config;
    out->ready = boxout_size(&config->files, config->names[BOXOUT_OUTPUT], &out->lanes[BOXOUT_OUTPUT].written) &&
                 boxout_size(&config->files, config->names[BOXOUT_ERRORS], &out->lanes[BOXOUT_ERRORS].written);
    return out->ready;
}

boxout_took boxout_add(boxout *out, boxout_stream stream, core_str_t bytes, uint64_t now_ms) {
    boxout_took took = {BOXOUT_REFUSED, 0};
    if (!boxout_known(out, stream) || (bytes.ptr == NULL && bytes.len > 0)) {
        return took;
    }
    took.code = BOXOUT_OK;
    while (took.code == BOXOUT_OK && took.taken < bytes.len) {
        core_str_t rest = {bytes.ptr + took.taken, bytes.len - took.taken};
        if (boxout_space(out, stream) == 0) {
            out->lanes[stream].dropped += rest.len;
            return (boxout_took){BOXOUT_LIMIT, bytes.len};
        }
        took.taken += boxout_store(out, stream, rest, now_ms);
        if (out->lanes[stream].used == BOXOUT_BUFFER_BYTES && !boxout_write(out, stream)) {
            took.code = BOXOUT_FAILED;
        }
    }
    return took;
}

boxout_rc boxout_flush(boxout *out, uint64_t now_ms, bool force) {
    boxout_rc result = BOXOUT_OK;
    if (out == NULL || !out->ready) {
        return BOXOUT_REFUSED;
    }
    for (boxout_stream stream = BOXOUT_OUTPUT; stream < BOXOUT_STREAMS; stream++) {
        bool due = force || now_ms - out->lanes[stream].oldest_ms >= out->config.longest_wait_ms;
        if (due && !boxout_write(out, stream)) {
            result = BOXOUT_FAILED;
        }
    }
    return result;
}

bool boxout_waits(const boxout *out) {
    return out != NULL && out->lanes[BOXOUT_OUTPUT].used + out->lanes[BOXOUT_ERRORS].used > 0;
}

size_t boxout_room(const boxout *out, boxout_stream stream) {
    if (!boxout_known(out, stream)) {
        return 0;
    }
    return boxout_space(out, stream) == 0 ? BOXOUT_BUFFER_BYTES : BOXOUT_BUFFER_BYTES - out->lanes[stream].used;
}

uint64_t boxout_dropped(const boxout *out, boxout_stream stream) {
    return boxout_known(out, stream) ? out->lanes[stream].dropped : 0;
}
