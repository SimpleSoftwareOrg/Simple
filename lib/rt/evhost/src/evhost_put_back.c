#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/src/evhost_internal.h"

enum { FIRST_GROUPS = 2 };

typedef struct judge {
    const evhost_left *left;
    uint32_t groups;
    bool of_another;
} judge;

static bool begins_a_start(const judge *seen, const rawfile_record *record) {
    ev_version version;
    if (seen->groups < FIRST_GROUPS) return record->type == RAWFILE_OPEN;
    if (record->type != RAWFILE_EVENT || record->head.kind != EV_KIND_VERSION || record->head.len != sizeof version) return false;
    memcpy(&version, record->payload, sizeof version);
    return memcmp(version.digest, seen->left->digest, sizeof version.digest) == 0;
}

static bool visit(void *context, const rawfile_record *record) {
    judge *seen = context;
    if (record->offset != record->group) return true;
    seen->groups++;
    if (seen->groups <= FIRST_GROUPS && !begins_a_start(seen, record)) seen->of_another = true;
    return true;
}

static evhost_rc cut_back(const evhost_config *config, const evhost_left *left) {
    rawfile file;
    rawfile_opened opened;
    judge seen = {.left = left};
    rawfile_aside aside = {.buffer = config->memory.bytes, .buffer_bytes = config->group_bytes + RAWFILE_COMMIT_BYTES};
    const rawfile_open_args args = {.files = config->files, .random = config->random, .name = config->file_name, .guard = config->guard,
                                    .group_max = config->group_bytes, .buffer = aside.buffer, .buffer_bytes = aside.buffer_bytes,
                                    .visit = visit, .context = &seen, .begin = left->place};
    rawfile_rc result = rawfile_open(&file, &args, &opened);
    if (result == RAWFILE_OK && !seen.of_another) result = rawfile_set_aside(&file, left->place.offset + RAWFILE_COMMIT_BYTES, &aside);
    rawfile_close(&file);
    return result == RAWFILE_OK && seen.of_another ? EVHOST_STRANGER : evhost_file_failure(result);
}

evhost_rc evhost_put_back(const evhost_config *config, const evhost_left *left) {
    evhost_rc result;
    if (config == NULL || left == NULL || left->place.offset == 0 || left->place.group == 0) return EVHOST_ARG;
    result = evhost_config_check(config);
    if (result != EVHOST_OK) return result;
    if (config->lock.ops->acquire(config->lock.ctx, config->lock_key, EVHOST_LOCK_DEADLINE) != PORTS_LOCK_OK) return EVHOST_LOCKED;
    result = cut_back(config, left);
    (void)config->lock.ops->release(config->lock.ctx);
    return result;
}
