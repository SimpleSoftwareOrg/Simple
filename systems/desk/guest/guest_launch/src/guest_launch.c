#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/desk/guest/guest_launch/guest_launch.h"

typedef struct guest_launch_writer {
    char *buffer;
    uint32_t used;
    uint32_t count;
    bool writing;
} guest_launch_writer;

static uint32_t guest_launch_path_byte_code(unsigned char byte) {
    if (byte < 0x20u || byte == 0x7fu) return GUEST_LAUNCH_PATH_CONTROL;
    if (byte == ',') return GUEST_LAUNCH_PATH_COMMA;
    return GUEST_LAUNCH_OK;
}

static bool guest_launch_dotdot_at(const char *path, uint32_t index) {
    if (path[index] != '.') return false;
    if (path[index + 1u] != '.') return false;
    if (index > 0u && path[index - 1u] != '/') return false;
    return path[index + 2u] == '\0' || path[index + 2u] == '/';
}

static uint32_t guest_launch_check_path(const char *path) {
    uint32_t index = 0u;
    if (path == NULL || path[0] != '/') return GUEST_LAUNCH_PATH_ABSOLUTE;
    while (path[index] != '\0') {
        unsigned char byte = (unsigned char)path[index];
        uint32_t status;
        if (index >= GUEST_LAUNCH_PATH_BYTES_MAX) return GUEST_LAUNCH_PATH_LENGTH;
        status = guest_launch_path_byte_code(byte);
        if (status != GUEST_LAUNCH_OK) return status;
        if (guest_launch_dotdot_at(path, index)) return GUEST_LAUNCH_PATH_DOTDOT;
        index += 1u;
    }
    return GUEST_LAUNCH_OK;
}

static bool guest_launch_name_byte_ok(unsigned char byte) {
    if (byte >= 'a' && byte <= 'z') return true;
    if (byte >= '0' && byte <= '9') return true;
    return byte == '-';
}

static bool guest_launch_name_ok(const char *name, uint32_t max_bytes) {
    uint32_t index = 0u;
    if (name == NULL) return false;
    while (name[index] != '\0') {
        unsigned char byte = (unsigned char)name[index];
        if (index >= max_bytes) return false;
        if (!guest_launch_name_byte_ok(byte)) return false;
        index += 1u;
    }
    return index > 0u;
}

static uint32_t guest_launch_check_paths(const guest_launch_settings *settings) {
    uint32_t status;
    status = guest_launch_check_path(settings->image_path);
    if (status != GUEST_LAUNCH_OK) return status;
    status = guest_launch_check_path(settings->monitor_socket_path);
    if (status != GUEST_LAUNCH_OK) return status;
    status = guest_launch_check_path(settings->console_socket_path);
    if (status != GUEST_LAUNCH_OK) return status;
    return guest_launch_check_path(settings->shared_folder_path);
}

static uint32_t guest_launch_check_limits(const guest_launch_settings *settings) {
    if (settings->memory_mib < GUEST_LAUNCH_MEMORY_MIN_MIB ||
        settings->memory_mib > GUEST_LAUNCH_MEMORY_MAX_MIB) return GUEST_LAUNCH_MEMORY;
    if (settings->cpu_count < GUEST_LAUNCH_CPU_MIN ||
        settings->cpu_count > GUEST_LAUNCH_CPU_MAX) return GUEST_LAUNCH_CPU;
    if (!guest_launch_name_ok(settings->guest_name, GUEST_LAUNCH_GUEST_NAME_BYTES_MAX)) {
        return GUEST_LAUNCH_GUEST_NAME;
    }
    if (!guest_launch_name_ok(settings->tap_name, GUEST_LAUNCH_TAP_NAME_BYTES_MAX)) {
        return GUEST_LAUNCH_TAP_NAME;
    }
    return GUEST_LAUNCH_OK;
}

static uint32_t guest_launch_check_settings(const guest_launch_settings *settings) {
    uint32_t status = guest_launch_check_paths(settings);
    if (status != GUEST_LAUNCH_OK) return status;
    return guest_launch_check_limits(settings);
}

static uint32_t guest_launch_text_len(const char *text) {
    uint32_t length = 0u;
    while (text[length] != '\0') {
        length += 1u;
    }
    return length;
}

static void guest_launch_emit_raw(guest_launch_writer *writer, const char *text, uint32_t length) {
    if (writer->writing) {
        memcpy(writer->buffer + writer->used, text, length);
        writer->buffer[writer->used + length] = '\0';
    }
    writer->used += length + 1u;
    writer->count += 1u;
}

static void guest_launch_emit_text(guest_launch_writer *writer, const char *text) {
    guest_launch_emit_raw(writer, text, guest_launch_text_len(text));
}

static uint32_t guest_launch_u32_text(uint32_t value, char out[10]) {
    static const char digits[] = "0123456789";
    char reverse[10];
    uint32_t length = 0u;
    do {
        reverse[length] = digits[value % 10u];
        length += 1u;
        value /= 10u;
    } while (value != 0u);
    for (uint32_t index = 0u; index < length; index++) {
        out[index] = reverse[length - 1u - index];
    }
    return length;
}

static void guest_launch_emit_u32(guest_launch_writer *writer, uint32_t value) {
    char text[10];
    uint32_t length = guest_launch_u32_text(value, text);
    guest_launch_emit_raw(writer, text, length);
}

static void guest_launch_emit_join(guest_launch_writer *writer, const char *prefix,
                                   const char *middle, const char *suffix) {
    uint32_t prefix_len = guest_launch_text_len(prefix);
    uint32_t middle_len = guest_launch_text_len(middle);
    uint32_t suffix_len = guest_launch_text_len(suffix);
    if (writer->writing) {
        char *target = writer->buffer + writer->used;
        memcpy(target, prefix, prefix_len);
        memcpy(target + prefix_len, middle, middle_len);
        memcpy(target + prefix_len + middle_len, suffix, suffix_len);
        target[prefix_len + middle_len + suffix_len] = '\0';
    }
    writer->used += prefix_len + middle_len + suffix_len + 1u;
    writer->count += 1u;
}

static void guest_launch_emit_machine(guest_launch_writer *writer, const guest_launch_settings *settings) {
    guest_launch_emit_text(writer, "-name");
    guest_launch_emit_join(writer, "guest=", settings->guest_name, "");
    guest_launch_emit_text(writer, "-enable-kvm");
    guest_launch_emit_text(writer, "-nodefaults");
    guest_launch_emit_text(writer, "-m");
    guest_launch_emit_u32(writer, settings->memory_mib);
    guest_launch_emit_text(writer, "-smp");
    guest_launch_emit_u32(writer, settings->cpu_count);
}

static void guest_launch_emit_devices(guest_launch_writer *writer, const guest_launch_settings *settings) {
    guest_launch_emit_text(writer, "-drive");
    guest_launch_emit_join(writer, "file=", settings->image_path, ",if=virtio,media=disk");
    guest_launch_emit_text(writer, "-device");
    guest_launch_emit_text(writer, "virtio-vga,edid=on,xres=1280,yres=800");
    guest_launch_emit_text(writer, "-device");
    guest_launch_emit_text(writer, "virtio-keyboard-pci");
    guest_launch_emit_text(writer, "-device");
    guest_launch_emit_text(writer, "virtio-tablet-pci");
}

static void guest_launch_emit_monitor(guest_launch_writer *writer, const guest_launch_settings *settings) {
    guest_launch_emit_text(writer, "-qmp");
    guest_launch_emit_join(writer, "unix:", settings->monitor_socket_path, ",server=on,wait=off");
    guest_launch_emit_text(writer, "-vnc");
    guest_launch_emit_join(writer, "unix:", settings->console_socket_path, "");
}

static void guest_launch_emit_network(guest_launch_writer *writer, const guest_launch_settings *settings) {
    guest_launch_emit_text(writer, "-netdev");
    guest_launch_emit_join(writer, "tap,id=guestnet0,ifname=", settings->tap_name,
                           ",script=no,downscript=no");
    guest_launch_emit_text(writer, "-device");
    guest_launch_emit_text(writer, "virtio-net-pci,netdev=guestnet0");
    guest_launch_emit_text(writer, "-virtfs");
    guest_launch_emit_join(writer, "local,path=", settings->shared_folder_path,
                           ",mount_tag=media,security_model=none,readonly=on");
}

static void guest_launch_emit_all(guest_launch_writer *writer, const guest_launch_settings *settings) {
    guest_launch_emit_machine(writer, settings);
    guest_launch_emit_devices(writer, settings);
    guest_launch_emit_monitor(writer, settings);
    guest_launch_emit_network(writer, settings);
}

static uint32_t guest_launch_write_all(const guest_launch_settings *settings, char *buffer,
                                       uint32_t buffer_bytes, uint32_t *arg_count) {
    guest_launch_writer counter = {NULL, 0u, 0u, false};
    guest_launch_writer writer = {buffer, 0u, 0u, true};
    guest_launch_emit_all(&counter, settings);
    if (counter.count > GUEST_LAUNCH_ARGUMENT_COUNT_MAX) return GUEST_LAUNCH_ARGUMENT_COUNT;
    if (counter.used > GUEST_LAUNCH_ARGUMENT_BYTES_MAX) return GUEST_LAUNCH_ARGUMENT_BYTES;
    if (counter.used > buffer_bytes) return GUEST_LAUNCH_BUFFER_TOO_SMALL;
    guest_launch_emit_all(&writer, settings);
    *arg_count = writer.count;
    return GUEST_LAUNCH_OK;
}

uint32_t guest_launch_build(const guest_launch_settings *settings, char *buffer,
                            uint32_t buffer_bytes, uint32_t *arg_count) {
    uint32_t status;
    if (arg_count == NULL) return GUEST_LAUNCH_ARGUMENT;
    *arg_count = 0u;
    if (settings == NULL || buffer == NULL) return GUEST_LAUNCH_ARGUMENT;
    status = guest_launch_check_settings(settings);
    if (status != GUEST_LAUNCH_OK) return status;
    return guest_launch_write_all(settings, buffer, buffer_bytes, arg_count);
}
