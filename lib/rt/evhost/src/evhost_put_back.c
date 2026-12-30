#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evhost/src/evhost_internal.h"

static bool pass(void *context, const rawfile_record *record) {
    (void)context;
    (void)record;
    return true;
}

static evhost_rc cut_back(const evhost_config *config, const rawfile_place *place) {
    rawfile file;
    rawfile_opened opened;
    rawfile_aside aside = {.buffer = config->memory.bytes, .buffer_bytes = config->group_bytes + RAWFILE_COMMIT_BYTES};
    const rawfile_open_args args = {.files = config->files, .random = config->random, .name = config->file_name, .guard = config->guard,
                                    .group_max = config->group_bytes, .buffer = aside.buffer, .buffer_bytes = aside.buffer_bytes,
                                    .visit = pass, .begin = *place};
    rawfile_rc result = rawfile_open(&file, &args, &opened);
    if (result == RAWFILE_OK) result = rawfile_set_aside(&file, place->offset + RAWFILE_COMMIT_BYTES, &aside);
    rawfile_close(&file);
    return evhost_file_failure(result);
}

evhost_rc evhost_put_back(const evhost_config *config, const rawfile_place *place) {
    evhost_rc result;
    if (config == NULL || place == NULL || place->offset == 0 || place->group == 0) return EVHOST_ARG;
    result = evhost_config_check(config);
    if (result != EVHOST_OK) return result;
    if (config->lock.ops->acquire(config->lock.ctx, config->lock_key, EVHOST_LOCK_DEADLINE) != PORTS_LOCK_OK) return EVHOST_LOCKED;
    result = cut_back(config, place);
    (void)config->lock.ops->release(config->lock.ctx);
    return result;
}
