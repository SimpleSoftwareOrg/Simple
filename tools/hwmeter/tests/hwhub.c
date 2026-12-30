#include "tools/hwmeter/tests/hwhub.h"

#include <errno.h>
#include <string.h>

enum { HWHUB_HANDLE = 5 };

static hwline hwhub_spare;

static int32_t hwhub_socket(void *context) {
    (void)context;
    return HWHUB_HANDLE;
}

static int64_t hwhub_connect(void *context, int32_t descriptor, const char *socket_path) {
    hwhub *hub = context;
    (void)descriptor;
    (void)socket_path;
    hub->tries++;
    if (!hub->is_there) {
        return -(int64_t)ENOENT;
    }
    hub->held = 0;
    return 0;
}

static int64_t hwhub_ready(void *context, int32_t descriptor) {
    (void)context;
    (void)descriptor;
    return 0;
}

static void hwhub_source(hwhub *hub, const measureframe_record *record) {
    size_t len;
    memcpy(&hub->source, record->bytes, sizeof hub->source);
    len = hub->source.label_bytes;
    if (len >= sizeof hub->program) {
        len = sizeof hub->program - 1u;
    }
    memset(hub->program, 0, sizeof hub->program);
    memcpy(hub->program, record->bytes + sizeof hub->source, len);
    hub->sources++;
}

static void hwhub_frame(hwhub *hub, uint32_t len) {
    measureframe_record record;
    hwline *target = hub->count < HWHUB_LINES ? &hub->line[hub->count] : &hwhub_spare;
    if (measureframe_read(hub->frame, len, &record) != MEASUREFRAME_OK) {
        hub->wrong++;
        return;
    }
    if (record.entry == &measure_source_entry) {
        hwhub_source(hub, &record);
        return;
    }
    if (record.entry == &measure_machine_entry && hwevent_read(&record, target)) {
        hub->count++;
        return;
    }
    hub->wrong++;
}

static void hwhub_collect(hwhub *hub, const unsigned char *bytes, size_t len) {
    for (size_t index = 0; index < len; index++) {
        uint32_t length = 0;
        hub->frame[hub->held] = bytes[index];
        hub->held++;
        memcpy(&length, hub->frame, sizeof length);
        if (hub->held < MEASUREFRAME_HEAD_BYTES || (hub->held < length && hub->held < sizeof hub->frame)) {
            continue;
        }
        hwhub_frame(hub, hub->held);
        hub->held = 0;
    }
}

static int64_t hwhub_send(void *context, int32_t descriptor, const void *buf, size_t len) {
    hwhub *hub = context;
    (void)descriptor;
    if (!hub->is_there) {
        return -(int64_t)EPIPE;
    }
    if (!hub->takes) {
        return -(int64_t)EAGAIN;
    }
    hwhub_collect(hub, buf, len);
    return (int64_t)len;
}

static int64_t hwhub_recv(void *context, int32_t descriptor, void *buf, size_t cap) {
    hwhub *hub = context;
    size_t len;
    size_t take;
    (void)descriptor;
    if (!hub->is_there) {
        return 0;
    }
    if (hub->wish == NULL || hub->wish[0] == '\0') {
        return -(int64_t)EAGAIN;
    }
    len = strlen(hub->wish);
    take = len < cap ? len : cap;
    if (hub->piece > 0u && take > hub->piece) {
        take = hub->piece;
    }
    memcpy(buf, hub->wish, take);
    hub->wish += take;
    return (int64_t)take;
}

const qmp_sys hwhub_sys = {
    hwhub_socket,
    hwhub_connect,
    hwhub_ready,
    hwhub_ready,
    hwhub_send,
    hwhub_recv,
    hwhub_ready,
};
