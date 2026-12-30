#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "systems/desk/guest/guest_launch/src/guest_launch_internal.h"

enum {
    GUEST_LAUNCH_VALUE_MEMORY = GUEST_LAUNCH_TEXT_COUNT,
    GUEST_LAUNCH_VALUE_CPU,
    GUEST_LAUNCH_VALUE_NONE,
    GUEST_LAUNCH_NUMBER_BYTES = 11
};

typedef struct guest_launch_row {
    const char *flag;
    const char *before;
    const char *after;
    uint32_t value;
} guest_launch_row;

typedef struct guest_launch_writer {
    char *buffer;
    uint32_t used;
    uint32_t count;
} guest_launch_writer;

static const guest_launch_row guest_launch_rows[] = {
    {"-name", "guest=", "", GUEST_LAUNCH_NAME},
    {"-machine", "q35,accel=kvm,i8042=off,dump-guest-core=off", "", GUEST_LAUNCH_VALUE_NONE},
    {"-cpu", "host", "", GUEST_LAUNCH_VALUE_NONE},
    {"-smp", "", "", GUEST_LAUNCH_VALUE_CPU},
    {"-m", "", "", GUEST_LAUNCH_VALUE_MEMORY},
    {"-nodefaults", NULL, NULL, GUEST_LAUNCH_VALUE_NONE},
    {"-no-user-config", NULL, NULL, GUEST_LAUNCH_VALUE_NONE},
    {"-sandbox", "on,obsolete=deny,resourcecontrol=deny", "", GUEST_LAUNCH_VALUE_NONE},
    {"-kernel", "", "", GUEST_LAUNCH_KERNEL},
    {"-initrd", "", "", GUEST_LAUNCH_INITRD},
    {"-append", "console=ttyS0 quiet net.ifnames=0 panic=5", "", GUEST_LAUNCH_VALUE_NONE},
    {"-no-reboot", NULL, NULL, GUEST_LAUNCH_VALUE_NONE},
    {"-serial", "file:", "/console.log", GUEST_LAUNCH_RUN_FOLDER},
    {"-drive", "file=", ",format=qcow2,if=virtio,readonly=on", GUEST_LAUNCH_IMAGE},
    {"-object", "secret,id=profile-key,file=", "", GUEST_LAUNCH_PROFILE_KEY},
    {"-drive", "file=", ",format=qcow2,if=virtio,encrypt.key-secret=profile-key,discard=unmap",
     GUEST_LAUNCH_PROFILE},
    {"-device", "virtio-vga,edid=on,xres=1280,yres=800", "", GUEST_LAUNCH_VALUE_NONE},
    {"-device", "virtio-keyboard-pci", "", GUEST_LAUNCH_VALUE_NONE},
    {"-device", "virtio-tablet-pci", "", GUEST_LAUNCH_VALUE_NONE},
    {"-netdev",
     "user,id=net,restrict=on,ipv6=off,guestfwd=tcp:10.0.2.100:3128-cmd:socat -t 300 FD:0,,shut-down UNIX-CONNECT:", "",
     GUEST_LAUNCH_FILTER_SOCKET},
    {"-device", "virtio-net-pci,netdev=net", "", GUEST_LAUNCH_VALUE_NONE},
    {"-virtfs", "local,path=", "/config,mount_tag=config,security_model=none,readonly=on",
     GUEST_LAUNCH_RUN_FOLDER},
    {"-virtfs", "local,path=", ",mount_tag=media,security_model=none,readonly=on",
     GUEST_LAUNCH_SHARED_FOLDER},
    {"-device", "virtio-serial-pci", "", GUEST_LAUNCH_VALUE_NONE},
    {"-chardev", "socket,id=read,path=", ",server=on,wait=off", GUEST_LAUNCH_READER_SOCKET},
    {"-device", "virtserialport,chardev=read,name=desk.read", "", GUEST_LAUNCH_VALUE_NONE},
    {"-qmp", "unix:", ",server=on,wait=off", GUEST_LAUNCH_MONITOR_SOCKET},
    {"-qmp", "unix:", "/stop.sock,server=on,wait=off", GUEST_LAUNCH_RUN_FOLDER},
    {"-vnc", "unix:", "", GUEST_LAUNCH_CONSOLE_SOCKET},
    {"-trace", "enable=virtio_input_queue_full", "", GUEST_LAUNCH_VALUE_NONE},
    {"-pidfile", "", "/qemu.pid", GUEST_LAUNCH_RUN_FOLDER},
};

static void guest_launch_put(guest_launch_writer *writer, const char *text) {
    for (uint32_t index = 0u; text[index] != '\0'; index++) {
        if (writer->buffer != NULL) writer->buffer[writer->used] = text[index];
        writer->used++;
    }
}

static void guest_launch_end(guest_launch_writer *writer) {
    if (writer->buffer != NULL) writer->buffer[writer->used] = '\0';
    writer->used++;
    writer->count++;
}

static const char *guest_launch_number_text(uint32_t value, char out[GUEST_LAUNCH_NUMBER_BYTES]) {
    static const char digits[] = "0123456789";
    uint32_t start = GUEST_LAUNCH_NUMBER_BYTES - 1u;
    out[start] = '\0';
    do {
        start--;
        out[start] = digits[value % CORE_DECIMAL_BASE];
        value /= CORE_DECIMAL_BASE;
    } while (value != 0u);
    return out + start;
}

static const char *guest_launch_value_text(const guest_launch_settings *settings, uint32_t value,
                                           char number[GUEST_LAUNCH_NUMBER_BYTES]) {
    if (value < GUEST_LAUNCH_TEXT_COUNT) return settings->texts[value];
    if (value == GUEST_LAUNCH_VALUE_MEMORY) return guest_launch_number_text(settings->memory_mib, number);
    if (value == GUEST_LAUNCH_VALUE_CPU) return guest_launch_number_text(settings->cpu_count, number);
    return "";
}

static void guest_launch_emit_row(guest_launch_writer *writer, const guest_launch_row *row,
                                  const guest_launch_settings *settings) {
    char number[GUEST_LAUNCH_NUMBER_BYTES];
    const char *text = guest_launch_value_text(settings, row->value, number);
    if (text == NULL) return;
    guest_launch_put(writer, row->flag);
    guest_launch_end(writer);
    if (row->before == NULL) return;
    guest_launch_put(writer, row->before);
    guest_launch_put(writer, text);
    guest_launch_put(writer, row->after);
    guest_launch_end(writer);
}

static void guest_launch_emit_all(guest_launch_writer *writer, const guest_launch_settings *settings) {
    for (size_t index = 0u; index < sizeof guest_launch_rows / sizeof guest_launch_rows[0]; index++) {
        guest_launch_emit_row(writer, &guest_launch_rows[index], settings);
    }
}

static uint32_t guest_launch_room(const guest_launch_settings *settings, uint32_t buffer_bytes) {
    guest_launch_writer counter = {NULL, 0u, 0u};
    guest_launch_emit_all(&counter, settings);
    if (counter.count > GUEST_LAUNCH_ARGUMENT_COUNT_MAX) return GUEST_LAUNCH_ARGUMENT_COUNT;
    if (counter.used > GUEST_LAUNCH_ARGUMENT_BYTES_MAX) return GUEST_LAUNCH_ARGUMENT_BYTES;
    return counter.used > buffer_bytes ? GUEST_LAUNCH_BUFFER_TOO_SMALL : GUEST_LAUNCH_OK;
}

uint32_t guest_launch_build(const guest_launch_settings *settings, char *buffer,
                            uint32_t buffer_bytes, uint32_t *arg_count) {
    guest_launch_writer writer = {buffer, 0u, 0u};
    uint32_t status;
    if (arg_count == NULL) return GUEST_LAUNCH_ARGUMENT;
    *arg_count = 0u;
    if (settings == NULL || buffer == NULL) return GUEST_LAUNCH_ARGUMENT;
    status = guest_launch_check_settings(settings);
    if (status == GUEST_LAUNCH_OK) status = guest_launch_room(settings, buffer_bytes);
    if (status != GUEST_LAUNCH_OK) return status;
    guest_launch_emit_all(&writer, settings);
    *arg_count = writer.count;
    return GUEST_LAUNCH_OK;
}
