#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/parse.h"
#include "systems/desk/guest/guest_launch/src/guest_launch_internal.h"

enum { DOTS_BYTES = sizeof ".." - 1 };

static bool guest_launch_name_byte_ok(unsigned char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '-';
}

static bool guest_launch_plain_byte_ok(unsigned char byte) {
    return guest_launch_name_byte_ok(byte) || (byte >= 'A' && byte <= 'Z') || byte == '/' ||
           byte == '_' || byte == '.';
}

static uint32_t guest_launch_path_byte_code(uint32_t field, unsigned char byte) {
    if (core_ascii_control(byte)) return GUEST_LAUNCH_PATH_CONTROL;
    if (byte == ',') return GUEST_LAUNCH_PATH_COMMA;
    if (field == GUEST_LAUNCH_FILTER_SOCKET && !guest_launch_plain_byte_ok(byte)) {
        return GUEST_LAUNCH_PATH_PLAIN;
    }
    return GUEST_LAUNCH_OK;
}

static bool guest_launch_dotdot_at(const char *path, uint32_t index) {
    if (path[index] != '.' || path[index + 1u] != '.') return false;
    if (index > 0u && path[index - 1u] != '/') return false;
    return path[index + DOTS_BYTES] == '\0' || path[index + DOTS_BYTES] == '/';
}

static uint32_t guest_launch_path_limit(uint32_t field) {
    if (field == GUEST_LAUNCH_RUN_FOLDER) return GUEST_LAUNCH_RUN_FOLDER_BYTES_MAX;
    if (field == GUEST_LAUNCH_FILTER_SOCKET || field == GUEST_LAUNCH_READER_SOCKET ||
        field == GUEST_LAUNCH_MONITOR_SOCKET || field == GUEST_LAUNCH_CONSOLE_SOCKET) {
        return GUEST_LAUNCH_SOCKET_BYTES_MAX;
    }
    return GUEST_LAUNCH_PATH_BYTES_MAX;
}

static uint32_t guest_launch_path_status(uint32_t field, const char *path) {
    uint32_t limit = guest_launch_path_limit(field);
    if (path == NULL || path[0] != '/') return GUEST_LAUNCH_PATH_ABSOLUTE;
    for (uint32_t index = 0u; path[index] != '\0'; index++) {
        uint32_t status;
        if (index >= limit) return GUEST_LAUNCH_PATH_LENGTH;
        status = guest_launch_path_byte_code(field, (unsigned char)path[index]);
        if (status != GUEST_LAUNCH_OK) return status;
        if (guest_launch_dotdot_at(path, index)) return GUEST_LAUNCH_PATH_DOTDOT;
    }
    return GUEST_LAUNCH_OK;
}

static uint32_t guest_launch_name_status(const char *name) {
    uint32_t index = 0u;
    if (name == NULL) return GUEST_LAUNCH_GUEST_NAME;
    while (name[index] != '\0') {
        if (index >= GUEST_LAUNCH_GUEST_NAME_BYTES_MAX) return GUEST_LAUNCH_GUEST_NAME;
        if (!guest_launch_name_byte_ok((unsigned char)name[index])) return GUEST_LAUNCH_GUEST_NAME;
        index++;
    }
    return index > 0u ? GUEST_LAUNCH_OK : GUEST_LAUNCH_GUEST_NAME;
}

uint32_t guest_launch_text_status(uint32_t field, const char *text) {
    if (field >= GUEST_LAUNCH_TEXT_COUNT) return GUEST_LAUNCH_ARGUMENT;
    if (field == GUEST_LAUNCH_NAME) return guest_launch_name_status(text);
    if (field == GUEST_LAUNCH_INITRD && text == NULL) return GUEST_LAUNCH_OK;
    return guest_launch_path_status(field, text);
}

uint32_t guest_launch_memory_status(uint32_t memory_mib) {
    if (memory_mib < GUEST_LAUNCH_MEMORY_MIN_MIB || memory_mib > GUEST_LAUNCH_MEMORY_MAX_MIB) {
        return GUEST_LAUNCH_MEMORY;
    }
    return GUEST_LAUNCH_OK;
}

uint32_t guest_launch_cpu_status(uint32_t cpu_count) {
    if (cpu_count < GUEST_LAUNCH_CPU_MIN || cpu_count > GUEST_LAUNCH_CPU_MAX) return GUEST_LAUNCH_CPU;
    return GUEST_LAUNCH_OK;
}

uint32_t guest_launch_check_settings(const guest_launch_settings *settings) {
    uint32_t status;
    for (uint32_t field = 0u; field < GUEST_LAUNCH_TEXT_COUNT; field++) {
        status = guest_launch_text_status(field, settings->texts[field]);
        if (status != GUEST_LAUNCH_OK) return status;
    }
    status = guest_launch_apart_status(settings);
    if (status == GUEST_LAUNCH_OK) status = guest_launch_memory_status(settings->memory_mib);
    return status != GUEST_LAUNCH_OK ? status : guest_launch_cpu_status(settings->cpu_count);
}
