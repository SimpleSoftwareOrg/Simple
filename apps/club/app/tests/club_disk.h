#ifndef APPS_CLUB_APP_TESTS_CLUB_DISK_H
#define APPS_CLUB_APP_TESTS_CLUB_DISK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/root/root.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/simfs/simfs.h"

enum { CLUB_DISK_FILES = 8, CLUB_DISK_RUN_BYTES = 16777216, CLUB_DISK_STORE_BYTES = 268435456 };

__attribute__((warn_unused_result)) uint64_t club_disk_bytes(const root_config *root);
__attribute__((warn_unused_result)) bool club_disk_ready(hostsim_config *config);
__attribute__((warn_unused_result)) bool club_disk_ready_for(hostsim_config *config, uint64_t run_bytes);
__attribute__((warn_unused_result)) bool club_disk_fault(const simfs_fault_t *fault);
void club_disk_room(uint64_t free_bytes);
void club_disk_room_back(void);
__attribute__((warn_unused_result)) bool club_disk_revive(void);
__attribute__((warn_unused_result)) uint64_t club_disk_steps(void);
__attribute__((warn_unused_result)) uint64_t club_disk_fsyncs(void);

#endif
