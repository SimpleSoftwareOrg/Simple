#include "lib/drv/boxkeep/src/boxkeep_parts.h"

enum { BOXKEEP_US_PER_MS = 1000, BOXKEEP_BYTES_PER_KIB = 1024 };

void boxkeep_fail(boxkeep *keep, uint64_t now_ms) {
    keep->failing = true;
    keep->retry_at_ms = now_ms + keep->config.retry_ms;
}

bool boxkeep_save(boxkeep *keep, uint64_t now_ms, bool all) {
    if (keep->failing && now_ms < keep->retry_at_ms) {
        return false;
    }
    if (boxout_flush(&keep->out, now_ms, all || keep->failing) != BOXOUT_OK) {
        boxkeep_fail(keep, now_ms);
        return false;
    }
    keep->failing = false;
    return true;
}

static uint32_t boxkeep_narrow(uint64_t value) {
    return value < UINT32_MAX ? value & UINT32_MAX : UINT32_MAX;
}

static bool boxkeep_write_end(boxkeep *keep) {
    uint8_t bytes[ATTEMPTFILE_END_BYTES];
    attemptfile_end end = {.key = keep->key, .cause = ATTEMPTFILE_CAUSE_EXIT, .code = keep->code};
    end.cpu_ms = boxkeep_narrow((keep->exit.user_time_us + keep->exit.system_time_us) / BOXKEEP_US_PER_MS);
    end.peak_kib = boxkeep_narrow(keep->exit.max_rss_bytes / BOXKEEP_BYTES_PER_KIB);
    return boxout_digest(&keep->out, end.result_digest) && attemptfile_end_write(bytes, &end)
        && boxkeep_store(keep, keep->records[ATTEMPTFILE_END], bytes, sizeof bytes);
}

bool boxkeep_finish(boxkeep *keep, uint64_t now_ms) {
    if (!boxkeep_save(keep, now_ms, true)) {
        return false;
    }
    if (!boxkeep_write_end(keep)) {
        boxkeep_fail(keep, now_ms);
        return false;
    }
    (void)pproc_close(&keep->program);
    boxkeep_release(keep);
    return true;
}
