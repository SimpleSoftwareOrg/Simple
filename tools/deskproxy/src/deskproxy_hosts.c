#include <string.h>

#include "tools/deskimage/base/deskimage_base.h"
#include "tools/deskproxy/deskproxy.h"

static const core_str_t below_mark = {"*.", 2u};

bool deskproxy_name_valid(core_str_t name) {
    static deskimage_error error;
    return deskimage_hostname_check(&error, name, NULL, 0u);
}

static bool deskproxy_hosts_add(deskproxy_hosts *hosts, core_str_t line) {
    core_str_t name = line;
    bool below = core_str_starts_with(line, below_mark);
    if (below) {
        name = (core_str_t){line.ptr + below_mark.len, line.len - below_mark.len};
    }
    if (hosts->count >= DESKPROXY_HOSTS_MAX || name.len > DESKPROXY_HOST_BYTES || !deskproxy_name_valid(name)) {
        return false;
    }
    deskproxy_host *row = &hosts->rows[hosts->count];
    memcpy(row->name, name.ptr, name.len);
    row->length = (uint32_t)name.len;
    row->below = below;
    hosts->count++;
    return true;
}

static size_t deskproxy_line_end(core_str_t text, size_t start) {
    size_t position = start;
    while (position < text.len && text.ptr[position] != '\n') {
        position++;
    }
    return position;
}

bool deskproxy_hosts_read(deskproxy_hosts *hosts, core_str_t text) {
    size_t start = 0;
    hosts->count = 0;
    while (start < text.len) {
        size_t end = deskproxy_line_end(text, start);
        if (!deskproxy_hosts_add(hosts, (core_str_t){text.ptr + start, end - start})) {
            hosts->count = 0;
            return false;
        }
        start = end + 1u;
    }
    return hosts->count > 0u;
}

static bool deskproxy_host_matches(const deskproxy_host *row, core_str_t name) {
    core_str_t listed = {row->name, row->length};
    if (!row->below) {
        return core_str_eq(listed, name);
    }
    if (name.len < listed.len + 2u || name.ptr[name.len - listed.len - 1u] != '.') {
        return false;
    }
    return core_str_eq(listed, (core_str_t){name.ptr + (name.len - listed.len), listed.len});
}

bool deskproxy_hosts_allow(const deskproxy_hosts *hosts, core_str_t name) {
    if (!deskproxy_name_valid(name)) {
        return false;
    }
    for (uint32_t index = 0; index < hosts->count; index++) {
        if (deskproxy_host_matches(&hosts->rows[index], name)) {
            return true;
        }
    }
    return false;
}
