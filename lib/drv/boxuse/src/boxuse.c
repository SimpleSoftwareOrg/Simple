#include "lib/drv/boxuse/boxuse.h"

#include <string.h>

#include "lib/drv/boxuse/src/boxuse_parts.h"

enum { BOXUSE_KIB = 1024, BOXUSE_US_PER_MS = 1000, BOXUSE_LONGEST_FILE = 32 };

typedef struct boxuse_growth {
    boxuse_amount bytes;
    boxuse_amount operations;
} boxuse_growth;

static bool boxuse_is_path(core_str_t path, size_t spare) {
    return path.len == 0u || (path.ptr[0] == '/' && path.len < BOXUSE_PATH_BYTES - spare);
}

static bool boxuse_config_fits(const boxuse_config *config) {
    return config->sys != NULL && config->sys->read != NULL && boxuse_is_path(config->folder, BOXUSE_LONGEST_FILE)
        && boxuse_is_path(config->network, 0) && (config->network.len == 0u) == (config->card.len == 0u);
}

bool boxuse_begin(boxuse *use, const boxuse_config *config) {
    if (use == NULL || config == NULL || !boxuse_config_fits(config)) {
        return false;
    }
    memset(use, 0, sizeof *use);
    use->config = *config;
    use->stride = 1;
    boxuse_count(use, &use->start);
    return true;
}

static const boxuse_disk *boxuse_find_disk(const boxuse_counts *counts, kerndevice device) {
    for (uint32_t place = 0; place < counts->disks; place++) {
        const boxuse_disk *disk = &counts->disk[place];
        if (disk->device.major == device.major && disk->device.minor == device.minor) {
            return disk;
        }
    }
    return NULL;
}

static boxuse_growth boxuse_disk_growth(const boxuse_counts *start, const boxuse_counts *now) {
    static const boxuse_disk fresh = {.bytes = {0, true}, .operations = {0, true}};
    bool known = start->disks_known && now->disks_known;
    boxuse_growth growth = {{0, known}, {0, known}};
    uint32_t found = 0;
    for (uint32_t place = 0; place < now->disks; place++) {
        const boxuse_disk *after = &now->disk[place];
        const boxuse_disk *before = boxuse_find_disk(start, after->device);
        found += before != NULL ? 1u : 0u;
        before = before != NULL ? before : &fresh;
        growth.bytes = boxuse_added(growth.bytes, boxuse_grown(before->bytes, after->bytes));
        growth.operations = boxuse_added(growth.operations, boxuse_grown(before->operations, after->operations));
    }
    growth.bytes.known = growth.bytes.known && found == start->disks;
    growth.operations.known = growth.operations.known && found == start->disks;
    return growth;
}

static uint32_t boxuse_put(boxuse_figures *figures, boxuse_known bit, boxuse_amount amount, uint64_t unit) {
    uint64_t units = amount.value / unit + (amount.value % unit != 0u ? 1u : 0u);
    if (!amount.known || units >= BOXUSE_UNKNOWN) {
        return BOXUSE_UNKNOWN;
    }
    figures->known |= (uint32_t)bit;
    return units & UINT32_MAX;
}

void boxuse_report(boxuse *use, uint64_t run_ms, uint64_t space_bytes, boxuse_figures *figures) {
    boxuse_growth disk;
    boxuse_count(use, &use->now);
    disk = boxuse_disk_growth(&use->start, &use->now);
    *figures = (boxuse_figures){0};
    figures->run_ms = boxuse_put(figures, BOXUSE_RUN, (boxuse_amount){run_ms, true}, 1);
    figures->processor_ms = boxuse_put(figures, BOXUSE_PROCESSOR, boxuse_grown(use->start.processor_us, use->now.processor_us), BOXUSE_US_PER_MS);
    figures->memory_kib = boxuse_put(figures, BOXUSE_MEMORY, boxuse_highest_memory(use), BOXUSE_KIB);
    figures->space_kib = boxuse_put(figures, BOXUSE_SPACE, (boxuse_amount){space_bytes, true}, BOXUSE_KIB);
    figures->disk_operations = boxuse_put(figures, BOXUSE_OPERATIONS, disk.operations, 1);
    figures->disk_kib = boxuse_put(figures, BOXUSE_DISK, disk.bytes, BOXUSE_KIB);
    figures->network_kib = boxuse_put(figures, BOXUSE_NETWORK, boxuse_grown(use->start.network, use->now.network), BOXUSE_KIB);
    figures->rest_kib = boxuse_put(figures, BOXUSE_REST, boxuse_memory_at_rest(use), BOXUSE_KIB);
}
