#include "lib/drv/rootplan/tests/walk.h"

enum { FILES = 4, MARK_NAME_BYTES = 15, ANSWER_NAME_BYTES = 11 };

_Static_assert(sizeof "application.try" == MARK_NAME_BYTES + 1, "the watch knows the small file by the length of its name");
_Static_assert(sizeof "application" == ANSWER_NAME_BYTES + 1, "the watch knows the answer by the length of its name");

bool walk_disk_begin(walk_disk *disk) {
    if (!simfs_init(&disk->files, (simfs_storage){disk->bytes, sizeof disk->bytes}, FILES, ROOTANSWER_TEXT_BYTES * 2)) return false;
    disk->port = simfs_port(&disk->files);
    return true;
}

static void arm(walk_disk *disk, simfs_fault_t fault) {
    disk->is_broken = !simfs_fault(&disk->files, &fault) || disk->is_broken;
}

void walk_disk_dies_at(walk_disk *disk, uint64_t step) {
    disk->dies_at = simfs_steps(&disk->files) + step;
    arm(disk, (simfs_fault_t){.kind = SIMFS_FAULT_DIE, .arg = step});
}

bool walk_disk_is_dead(const walk_disk *disk) {
    return disk->dies_at > 0 && simfs_steps(&disk->files) >= disk->dies_at;
}

void walk_disk_full(walk_disk *disk, bool is_full) {
    disk->is_full = is_full;
    arm(disk, (simfs_fault_t){.kind = SIMFS_FAULT_NO_SPACE, .arg = is_full ? 0 : WALK_DISK_BYTES});
}

void walk_disk_revive(walk_disk *disk) {
    const bool was_dead = walk_disk_is_dead(disk);
    if (was_dead && !simfs_revive(&disk->files)) disk->is_broken = true;
    arm(disk, (simfs_fault_t){.kind = SIMFS_FAULT_NONE});
    disk->dies_at = 0;
    if (disk->is_full) walk_disk_full(disk, true);
}

void walk_disk_watch_mark(walk_disk *disk) {
    disk->watch = (simfs_watch){.fail_kind = SIMFS_WATCH_REPLACE, .fail_at = 1, .name_len = MARK_NAME_BYTES};
    simfs_watch_set(&disk->files, disk->mark_fails ? &disk->watch : NULL);
}

void walk_disk_fails_once(walk_disk *disk) {
    disk->watch = (simfs_watch){.fail_kind = SIMFS_WATCH_REPLACE, .fail_at = 1, .name_len = ANSWER_NAME_BYTES};
    simfs_watch_set(&disk->files, &disk->watch);
}
