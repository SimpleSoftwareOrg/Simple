#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/simproc/src/simproc_internal.h"

void simproc_orphan_signal(simproc *world, simproc_child *child, int32_t signal_number) {
    const simproc_program *program = &world->programs[child->program];
    bool ends = signal_number == SIGKILL || (signal_number == SIGTERM && !program->ignores_term);
    if (ends && !program->orphan_stuck) {
        memset(child, 0, sizeof *child);
    }
}

static void env_take(pproc_found_t *entry, const char *value, size_t len) {
    if (len >= PPROC_TAG_VALUE_MAX) {
        return;
    }
    memcpy(entry->value, value, len);
    entry->value[len] = '\0';
    entry->value_len = len & UINT32_MAX;
}

static bool env_value(const simproc_child *child, const char *tag, pproc_found_t *entry) {
    size_t tag_len = strlen(tag);
    size_t start = 0;
    while (start < child->env_len) {
        const char *word = child->env + start;
        size_t word_len = strlen(word);
        if (word_len >= tag_len && memcmp(word, tag, tag_len) == 0) {
            env_take(entry, word + tag_len, word_len - tag_len);
            return true;
        }
        start += word_len + 1u;
    }
    return false;
}

static int64_t scan_children(simproc *world, const char *tag, pproc_found_t *found, uint32_t capacity) {
    int64_t count = 0;
    for (uint32_t index = 0; index < SIMPROC_CHILDREN; index++) {
        const simproc_child *child = &world->children[index];
        pproc_found_t entry = {.group = child->pid};
        bool alive = child->state == SIMPROC_RUNNING || child->state == SIMPROC_ORPHAN;
        if (!alive || !env_value(child, tag, &entry)) {
            continue;
        }
        if (count < (int64_t)capacity) {
            found[count] = entry;
        }
        count++;
    }
    return count;
}

int64_t simproc_scan(void *ctx, const char *tag, pproc_found_t *found, uint32_t capacity) {
    simproc *world = ctx;
    int64_t result = 0;
    if (world == NULL || tag == NULL || tag[0] == '\0' || (found == NULL && capacity > 0u)) {
        return -(int64_t)EINVAL;
    }
    simproc_settle(world);
    if (!simproc_faulted(world, SIMPROC_CALL_SCAN, &result)) {
        result = scan_children(world, tag, found, capacity);
    }
    simproc_note(world, SIMPROC_CALL_SCAN, 0, result);
    return result;
}

uint32_t simproc_orphans_alive(const simproc *world) {
    uint32_t count = 0;
    if (world == NULL) {
        return 0;
    }
    for (uint32_t index = 0; index < SIMPROC_CHILDREN; index++) {
        count += world->children[index].state == SIMPROC_ORPHAN ? 1u : 0u;
    }
    return count;
}
