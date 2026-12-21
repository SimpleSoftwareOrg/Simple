#ifndef SYSTEMS_DESK_GUEST_GUEST_LAUNCH_GUEST_LAUNCH_H
#define SYSTEMS_DESK_GUEST_GUEST_LAUNCH_GUEST_LAUNCH_H

#include <stdint.h>

enum {
    GUEST_LAUNCH_OK = 0,
    GUEST_LAUNCH_ARGUMENT = 1,
    GUEST_LAUNCH_PATH_ABSOLUTE = 2,
    GUEST_LAUNCH_PATH_LENGTH = 3,
    GUEST_LAUNCH_PATH_CONTROL = 4,
    GUEST_LAUNCH_PATH_COMMA = 5,
    GUEST_LAUNCH_PATH_DOTDOT = 6,
    GUEST_LAUNCH_MEMORY = 7,
    GUEST_LAUNCH_CPU = 8,
    GUEST_LAUNCH_GUEST_NAME = 9,
    GUEST_LAUNCH_TAP_NAME = 10,
    GUEST_LAUNCH_ARGUMENT_COUNT = 11,
    GUEST_LAUNCH_ARGUMENT_BYTES = 12,
    GUEST_LAUNCH_BUFFER_TOO_SMALL = 13
};

enum {
    GUEST_LAUNCH_MEMORY_MIN_MIB = 1024,
    GUEST_LAUNCH_MEMORY_MAX_MIB = 16384,
    GUEST_LAUNCH_CPU_MIN = 1,
    GUEST_LAUNCH_CPU_MAX = 8,
    GUEST_LAUNCH_PATH_BYTES_MAX = 256,
    GUEST_LAUNCH_GUEST_NAME_BYTES_MAX = 32,
    GUEST_LAUNCH_TAP_NAME_BYTES_MAX = 15,
    GUEST_LAUNCH_ARGUMENT_BYTES_MAX = 65536,
    GUEST_LAUNCH_ARGUMENT_COUNT_MAX = 256
};

typedef struct guest_launch_settings {
    const char *image_path;
    uint32_t memory_mib;
    uint32_t cpu_count;
    const char *monitor_socket_path;
    const char *console_socket_path;
    const char *shared_folder_path;
    const char *guest_name;
    const char *tap_name;
} guest_launch_settings;

uint32_t guest_launch_build(const guest_launch_settings *settings, char *buffer,
                            uint32_t buffer_bytes, uint32_t *arg_count);

#endif
