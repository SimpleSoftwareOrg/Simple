#include <stdio.h>

#include "lib/io/posix_clock/posix_clock.h"
#include "tools/deskproxy/src/deskproxy_internal.h"

bool deskproxy_hosts_load(const char *path, deskproxy_hosts *hosts) {
    static char text[DESKPROXY_HOSTS_FILE_BYTES + 1];
    hosts->count = 0u;
    FILE *stream = fopen(path, "rb");
    if (stream == NULL) {
        return false;
    }
    size_t length = fread(text, 1u, sizeof text, stream);
    bool whole = ferror(stream) == 0 && length < sizeof text;
    if (fclose(stream) != 0 || !whole) {
        return false;
    }
    return deskproxy_hosts_read(hosts, (core_str_t){text, length});
}

static int64_t deskproxy_utc(void) {
    posix_clock_t clock;
    ports_wall_time_t wall = {0, 0u};
    if (!posix_clock_init_real(&clock)) {
        return 0;
    }
    ports_wall_t port = posix_wall_port(&clock);
    return port.ops->now_utc(port.ctx, &wall) == PORTS_WALL_OK ? wall.sec : 0;
}

static bool deskproxy_log_has_room(FILE *stream, size_t length, int64_t limit) {
    if (fseek(stream, 0L, SEEK_END) != 0) {
        return false;
    }
    int64_t size = ftell(stream);
    return size >= 0 && size + (int64_t)length <= limit;
}

void deskproxy_log_append(const char *path, const deskproxy_record *record) {
    static char buffer[DESKPROXY_LINE_BYTES * 2];
    char line[DESKPROXY_LINE_BYTES];
    size_t length = deskproxy_line_write(record, deskproxy_utc(), line, sizeof line);
    int64_t limit = record->verdict == DESKPROXY_ALLOWED ? DESKPROXY_LOG_BYTES : DESKPROXY_LOG_REFUSED_BYTES;
    FILE *stream = fopen(path, "ab");
    if (stream == NULL) {
        return;
    }
    if (setvbuf(stream, buffer, _IOFBF, sizeof buffer) == 0 && deskproxy_log_has_room(stream, length, limit)) {
        (void)fwrite(line, 1u, length, stream);
    }
    (void)fclose(stream);
}
