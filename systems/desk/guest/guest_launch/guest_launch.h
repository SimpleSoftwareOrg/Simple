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
    GUEST_LAUNCH_PATH_PLAIN = 10,
    GUEST_LAUNCH_ARGUMENT_COUNT = 11,
    GUEST_LAUNCH_ARGUMENT_BYTES = 12,
    GUEST_LAUNCH_BUFFER_TOO_SMALL = 13,
    GUEST_LAUNCH_PATH_SHOWN = 14,
    GUEST_LAUNCH_PATH_TWICE = 15,
    GUEST_LAUNCH_STATUS_COUNT = 16
};

enum {
    GUEST_LAUNCH_MEMORY_MIN_MIB = 1024,
    GUEST_LAUNCH_MEMORY_MAX_MIB = 16384,
    GUEST_LAUNCH_CPU_MIN = 1,
    GUEST_LAUNCH_CPU_MAX = 8,
    GUEST_LAUNCH_PATH_BYTES_MAX = 256,
    GUEST_LAUNCH_SOCKET_BYTES_MAX = 107,
    GUEST_LAUNCH_RUN_FOLDER_BYTES_MAX = 97,
    GUEST_LAUNCH_GUEST_NAME_BYTES_MAX = 32,
    GUEST_LAUNCH_ARGUMENT_BYTES_MAX = 65536,
    GUEST_LAUNCH_ARGUMENT_COUNT_MAX = 256
};

enum {
    GUEST_LAUNCH_NAME = 0,
    GUEST_LAUNCH_KERNEL,
    GUEST_LAUNCH_INITRD,
    GUEST_LAUNCH_IMAGE,
    GUEST_LAUNCH_PROFILE,
    GUEST_LAUNCH_PROFILE_KEY,
    GUEST_LAUNCH_FILTER_SOCKET,
    GUEST_LAUNCH_RUN_FOLDER,
    GUEST_LAUNCH_SHARED_FOLDER,
    GUEST_LAUNCH_READER_SOCKET,
    GUEST_LAUNCH_MONITOR_SOCKET,
    GUEST_LAUNCH_CONSOLE_SOCKET,
    GUEST_LAUNCH_TEXT_COUNT
};

typedef struct guest_launch_settings {
    const char *texts[GUEST_LAUNCH_TEXT_COUNT];
    uint32_t memory_mib;
    uint32_t cpu_count;
} guest_launch_settings;

__attribute__((warn_unused_result)) uint32_t guest_launch_text_status(uint32_t field, const char *text);
__attribute__((warn_unused_result)) uint32_t guest_launch_memory_status(uint32_t memory_mib);
__attribute__((warn_unused_result)) uint32_t guest_launch_cpu_status(uint32_t cpu_count);
__attribute__((warn_unused_result)) uint32_t guest_launch_build(const guest_launch_settings *settings, char *buffer,
                                                                uint32_t buffer_bytes, uint32_t *arg_count);

#endif
