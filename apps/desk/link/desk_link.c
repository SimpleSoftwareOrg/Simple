#include <string.h>

#include "apps/desk/link/desk_link.h"
#include "lib/fmt/deskplan/address/deskaddress.h"

enum { DESK_LINK_MODE = 0644 };

static const char desk_link_before[] =
    "<!doctype html><html lang=en><meta charset=utf-8><title>Desk start</title><h1>Desk</h1><p><a rel=noreferrer href=\"";
static const char desk_link_after[] = "</a></p></html>\n";

static core_str_t desk_link_name(const char *name) {
    return core_str_from_cstr(name);
}

static bool desk_link_line_names(core_str_t line, core_str_t host) {
    if (!deskaddress_is_wildcard(line)) {
        return core_str_eq(line, host);
    }
    core_str_t tail = {line.ptr + 1, line.len - 1u};
    return host.len > tail.len && core_str_eq((core_str_t){host.ptr + (host.len - tail.len), tail.len}, tail);
}

static core_str_t desk_link_take_line(core_str_t *rest) {
    size_t end = 0;
    while (end < rest->len && rest->ptr[end] != '\n') {
        end++;
    }
    core_str_t line = {rest->ptr, end};
    size_t used = end < rest->len ? end + 1u : end;
    *rest = (core_str_t){rest->ptr + used, rest->len - used};
    return line;
}

bool desk_link_host_ok(core_str_t hosts, core_str_t host, bool only_test) {
    bool named = false;
    size_t bad_at = 0;
    if (deskaddress_host(host, &bad_at) != DESKADDRESS_GOOD) {
        return false;
    }
    for (uint32_t count = 0; hosts.len > 0u; count++) {
        core_str_t line = desk_link_take_line(&hosts);
        if (count >= DESK_LINK_HOST_LINES_MOST || deskaddress_host_pattern(line, &bad_at) != DESKADDRESS_GOOD) {
            return false;
        }
        if (only_test && !deskaddress_is_test_host(line)) {
            return false;
        }
        named = named || desk_link_line_names(line, host);
    }
    return named;
}

bool desk_link_page(core_buf_t *out, const deskplan_start_t *start) {
    core_str_t path = {start->path, start->path_len};
    size_t bad_at = 0;
    if (!deskaddress_path(path, &bad_at)) {
        return false;
    }
    core_buf_put_str(out, desk_link_name(desk_link_before));
    core_buf_put_str(out, desk_link_name("https://"));
    core_buf_put(out, start->host, start->host_len);
    core_buf_put_str(out, path);
    core_buf_put_str(out, desk_link_name("\">"));
    core_buf_put_str(out, desk_link_name(desk_pages_start_link));
    core_buf_put_str(out, desk_link_name(desk_link_after));
    return !core_buf_overflow(out);
}

static bool desk_link_same_plan(const desk_pages_plan *loaded, const desk_link_pair *wanted) {
    return loaded->ready && memcmp(loaded->plan_hash, wanted->plan_hash, WORK_HASH_BYTES) == 0 &&
           memcmp(loaded->site_hash, wanted->site_hash, WORK_HASH_BYTES) == 0;
}

static bool desk_link_listed(ports_kfs_t run, desk_link_room *room, const desk_pages_plan *loaded) {
    size_t used = 0;
    core_str_t host = {loaded->plan.start.host, loaded->plan.start.host_len};
    if (!desk_pages_own_test(loaded) || run.ops->read_all(run.ctx, desk_link_name("hosts"),
            (ports_room_t){room->hosts, sizeof room->hosts}, &used) != PORTS_KFS_OK) {
        return false;
    }
    return desk_link_host_ok((core_str_t){room->hosts, used}, host, true);
}

static bool desk_link_put(ports_kfs_t config, core_str_t page) {
    core_str_t name = desk_link_name("start.html");
    size_t used = 0;
    if (config.ops->read_at(config.ctx, name, (ports_kfs_window_t){0u, NULL, 0u}, &used) != PORTS_KFS_OK) {
        return false;
    }
    return config.ops->replace(config.ctx, name, (ports_bytes_t){page.ptr, page.len}, DESK_LINK_MODE) == PORTS_KFS_OK;
}

desk_link_answer desk_link_write(const desk_link_folders *folders, desk_link_room *room, const desk_pages_plan *loaded, const desk_link_pair *wanted) {
    core_buf_t page;
    if (!desk_link_same_plan(loaded, wanted)) {
        return DESK_LINK_OTHER_PLAN;
    }
    if (!desk_link_listed(folders->run, room, loaded)) {
        return DESK_LINK_HOST_NOT_LISTED;
    }
    if (!core_buf_init(&page, room->page, sizeof room->page) || !desk_link_page(&page, &loaded->plan.start)) {
        return DESK_LINK_CANNOT_WRITE;
    }
    return desk_link_put(folders->config, core_buf_str(&page)) ? DESK_LINK_WRITTEN : DESK_LINK_CANNOT_WRITE;
}
