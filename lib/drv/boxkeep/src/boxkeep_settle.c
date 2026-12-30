#include <string.h>

#include "lib/drv/boxkeep/src/boxkeep_parts.h"

static boxkeep_rc boxkeep_settle_files(boxkeep *keep, attemptfile_started *started) {
    core_str_t text;
    ports_kfs_err_t result;
    boxkeep_presence end = boxkeep_look(keep, keep->records[ATTEMPTFILE_END]);
    if (end != BOXKEEP_ABSENT) {
        return end == BOXKEEP_PRESENT ? BOXKEEP_HAS_END : BOXKEEP_UNREADABLE;
    }
    result = boxkeep_load(keep, keep->records[ATTEMPTFILE_STARTED], &text);
    if (result == PORTS_KFS_E_NOT_FOUND) {
        return BOXKEEP_NOT_STARTED;
    }
    if (result != PORTS_KFS_OK || !attemptfile_started_read(text, started)
        || memcmp(&started->key, &keep->key, sizeof started->key) != 0) {
        return BOXKEEP_UNREADABLE;
    }
    return boxkeep_check_order(keep);
}

static boxkeep_rc boxkeep_settle_cause(boxkeep *keep, const attemptfile_started *started) {
    boxkeep_presence stop = boxkeep_look(keep, keep->names[BOXORDER_STOP]);
    keep->cause = started->boot == keep->config.boot ? ATTEMPTFILE_CAUSE_LOST : ATTEMPTFILE_CAUSE_REBOOT;
    if (stop == BOXKEEP_PRESENT) {
        keep->cause = ATTEMPTFILE_CAUSE_STOPPED;
    }
    return stop != BOXKEEP_UNKNOWN && boxkeep_open_output(keep) ? BOXKEEP_RUNS : BOXKEEP_UNREADABLE;
}

boxkeep_rc boxkeep_settle(boxkeep *keep, const boxkeep_config *config, const attemptfile_key *key) {
    attemptfile_started started;
    boxkeep_rc result = boxkeep_take(keep, config, key);
    if (result != BOXKEEP_RUNS) {
        return result;
    }
    result = boxkeep_settle_files(keep, &started);
    if (result == BOXKEEP_RUNS) {
        result = boxkeep_settle_cause(keep, &started);
    }
    if (result != BOXKEEP_RUNS) {
        boxkeep_release(keep);
        return result;
    }
    boxkeep_clear_begin(keep, boxkeep_now(keep), false);
    return BOXKEEP_RUNS;
}
