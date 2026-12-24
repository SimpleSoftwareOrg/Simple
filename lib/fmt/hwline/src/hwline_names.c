#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/hwline/src/hwline_names.h"

static const char *const hwline_names[HWLINE_COLUMNS] = {
    "at_ms",
    "span_ms",
    "fold",
    "seen",
    "machine",
    [HWLINE_HEAD_COLUMNS + HWLINE_CPU_SIZE] = "cpu_size",
    [HWLINE_HEAD_COLUMNS + HWLINE_CPU_OURS] = "cpu_ours",
    [HWLINE_HEAD_COLUMNS + HWLINE_CPU_OTHERS] = "cpu_others",
    [HWLINE_HEAD_COLUMNS + HWLINE_CPU_FREE] = "cpu_free",
    [HWLINE_HEAD_COLUMNS + HWLINE_CPU_OURS_LIMIT] = "cpu_ours_limit",
    [HWLINE_HEAD_COLUMNS + HWLINE_CPU_OURS_HELD] = "cpu_ours_held",
    [HWLINE_HEAD_COLUMNS + HWLINE_MEM_SIZE] = "mem_size",
    [HWLINE_HEAD_COLUMNS + HWLINE_MEM_OURS] = "mem_ours",
    [HWLINE_HEAD_COLUMNS + HWLINE_MEM_OTHERS] = "mem_others",
    [HWLINE_HEAD_COLUMNS + HWLINE_MEM_FREE] = "mem_free",
    [HWLINE_HEAD_COLUMNS + HWLINE_MEM_OURS_LIMIT] = "mem_ours_limit",
    [HWLINE_HEAD_COLUMNS + HWLINE_MEM_CACHE] = "mem_cache",
    [HWLINE_HEAD_COLUMNS + HWLINE_MEM_TMPFS] = "mem_tmpfs",
    [HWLINE_HEAD_COLUMNS + HWLINE_MEM_TMPFS_OURS] = "mem_tmpfs_ours",
    [HWLINE_HEAD_COLUMNS + HWLINE_SWAP_SIZE] = "swap_size",
    [HWLINE_HEAD_COLUMNS + HWLINE_SWAP_OURS] = "swap_ours",
    [HWLINE_HEAD_COLUMNS + HWLINE_SWAP_OTHERS] = "swap_others",
    [HWLINE_HEAD_COLUMNS + HWLINE_SWAP_FREE] = "swap_free",
    [HWLINE_HEAD_COLUMNS + HWLINE_CPU_WAIT] = "cpu_wait",
    [HWLINE_HEAD_COLUMNS + HWLINE_CPU_WAIT_OURS] = "cpu_wait_ours",
    [HWLINE_HEAD_COLUMNS + HWLINE_MEM_WAIT] = "mem_wait",
    [HWLINE_HEAD_COLUMNS + HWLINE_MEM_WAIT_OURS] = "mem_wait_ours",
    [HWLINE_HEAD_COLUMNS + HWLINE_IO_WAIT] = "io_wait",
    [HWLINE_HEAD_COLUMNS + HWLINE_IO_WAIT_OURS] = "io_wait_ours",
    [HWLINE_HEAD_COLUMNS + HWLINE_READ_OPS] = "read_ops",
    [HWLINE_HEAD_COLUMNS + HWLINE_READ_OPS_OURS] = "read_ops_ours",
    [HWLINE_HEAD_COLUMNS + HWLINE_WRITE_OPS] = "write_ops",
    [HWLINE_HEAD_COLUMNS + HWLINE_WRITE_OPS_OURS] = "write_ops_ours",
    [HWLINE_HEAD_COLUMNS + HWLINE_READ_KIB] = "read_kib",
    [HWLINE_HEAD_COLUMNS + HWLINE_READ_KIB_OURS] = "read_kib_ours",
    [HWLINE_HEAD_COLUMNS + HWLINE_WRITE_KIB] = "write_kib",
    [HWLINE_HEAD_COLUMNS + HWLINE_WRITE_KIB_OURS] = "write_kib_ours",
    [HWLINE_HEAD_COLUMNS + HWLINE_NET_SIZE_KIB] = "net_size_kib",
    [HWLINE_HEAD_COLUMNS + HWLINE_NET_IN_KIB] = "net_in_kib",
    [HWLINE_HEAD_COLUMNS + HWLINE_NET_OUT_KIB] = "net_out_kib",
    [HWLINE_HEAD_COLUMNS + HWLINE_CPU_HEAT] = "cpu_heat",
    [HWLINE_HEAD_COLUMNS + HWLINE_SELF_CPU_US] = "self_cpu_us",
    [HWLINE_HEAD_COLUMNS + HWLINE_LOST] = "lost",
    [HWLINE_HEAD_COLUMNS + HWLINE_BENT] = "bent",
    [HWLINE_HEAD_COLUMNS + HWLINE_DISK0_SIZE_KIB] = "disk0_size_kib",
    [HWLINE_HEAD_COLUMNS + HWLINE_DISK0_FREE_KIB] = "disk0_free_kib",
    [HWLINE_HEAD_COLUMNS + HWLINE_DISK0_BUSY] = "disk0_busy",
    [HWLINE_HEAD_COLUMNS + HWLINE_DISK0_WRITE_WAIT_US] = "disk0_write_wait_us",
    [HWLINE_HEAD_COLUMNS + HWLINE_DISK0_READ_KIB] = "disk0_read_kib",
    [HWLINE_HEAD_COLUMNS + HWLINE_DISK0_WRITE_KIB] = "disk0_write_kib",
    [HWLINE_HEAD_COLUMNS + HWLINE_DISK0_HEAT] = "disk0_heat",
    [HWLINE_HEAD_COLUMNS + HWLINE_DISK1_SIZE_KIB] = "disk1_size_kib",
    [HWLINE_HEAD_COLUMNS + HWLINE_DISK1_FREE_KIB] = "disk1_free_kib",
    [HWLINE_HEAD_COLUMNS + HWLINE_DISK1_BUSY] = "disk1_busy",
    [HWLINE_HEAD_COLUMNS + HWLINE_DISK1_WRITE_WAIT_US] = "disk1_write_wait_us",
    [HWLINE_HEAD_COLUMNS + HWLINE_DISK1_READ_KIB] = "disk1_read_kib",
    [HWLINE_HEAD_COLUMNS + HWLINE_DISK1_WRITE_KIB] = "disk1_write_kib",
    [HWLINE_HEAD_COLUMNS + HWLINE_DISK1_HEAT] = "disk1_heat",
    [HWLINE_COLUMNS - 1] = "whole",
};

static const char *const hwline_folds[] = {
    [HWLINE_FOLD_ONE] = "one",
    [HWLINE_FOLD_MEAN] = "mean",
    [HWLINE_FOLD_MIN] = "min",
    [HWLINE_FOLD_MAX] = "max",
};

const char *hwline_name(uint32_t place) {
    return place < HWLINE_COLUMNS ? hwline_names[place] : NULL;
}

const char *hwline_fold_name(hwline_fold fold) {
    return fold >= HWLINE_FOLD_ONE && fold <= HWLINE_FOLD_MAX ? hwline_folds[fold] : NULL;
}

bool hwline_label_valid(const char *label, size_t length) {
    if (length == 0u || length > HWLINE_MACHINE_MAX) {
        return false;
    }
    for (size_t index = 0; index < length; index++) {
        uint8_t byte = (uint8_t)label[index];
        if (!((byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '-')) {
            return false;
        }
    }
    return true;
}
