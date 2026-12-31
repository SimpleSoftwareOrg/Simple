#include <string.h>

#include "lib/drv/guestmon/src/guestmon_internal.h"

static const char guestmon_sweep_from[] = "shot";

static bool guestmon_port_valid(qmp_port port) {
    const qmp_port_ops *ops = port.ops;
    return ops != NULL && ops->connect != NULL && ops->send != NULL && ops->recv_line != NULL && ops->close != NULL;
}

static bool guestmon_kfs_valid(ports_kfs_t files) {
    const ports_kfs_ops_t *ops = files.ops;
    if (ops == NULL || ops->read_all == NULL || ops->read_at == NULL) {
        return false;
    }
    if (ops->replace == NULL || ops->append_sync == NULL || ops->list == NULL) {
        return false;
    }
    return ops->remove != NULL && ops->free_bytes != NULL;
}

static bool guestmon_kinds_unique(const uint16_t *list, size_t count) {
    for (size_t idx = 0u; idx < count; idx++) {
        if (list[idx] < EV_SCOPE_KINDS)
            return false;
        for (size_t prev = 0u; prev < idx; prev++) {
            if (list[prev] == list[idx])
                return false;
        }
    }
    return true;
}

static bool guestmon_kinds_valid(const guestmon_kinds *kinds) {
    uint16_t list[12] = {
        kinds->move_kind, kinds->button_kind, kinds->key_kind, kinds->shot_kind,
        kinds->done_kind, kinds->shot_done_kind, kinds->failed_kind,
        kinds->up_kind, kinds->down_kind, kinds->vm_event_kind, kinds->blob_stored_kind, kinds->release_kind,
    };
    return kinds->system < EV_MAX_SYSTEMS && guestmon_kinds_unique(list, sizeof list / sizeof list[0]);
}

static bool guestmon_timeout_ok(uint32_t timeout_ms) {
    if (timeout_ms == 0u) {
        return true;
    }
    return timeout_ms >= GUESTMON_TIMEOUT_MIN_MS && timeout_ms <= GUESTMON_TIMEOUT_MAX_MS;
}

static bool guestmon_ports_valid(const guestmon_config *config) {
    if (config->mono.ops == NULL || config->mono.ops->now_ms == NULL) {
        return false;
    }
    if (config->shots_reader.ops == NULL || config->shots_reader.ops->read_once == NULL) {
        return false;
    }
    return guestmon_port_valid(config->port) && guestmon_kfs_valid(config->shots);
}

static bool guestmon_config_valid(const guestmon_config *config) {
    if (config == NULL || config->host == NULL || config->blob_store == NULL) {
        return false;
    }
    if (!guestmon_ports_valid(config) || !guestmon_kinds_valid(&config->kinds)) {
        return false;
    }
    if (!guestmon_timeout_ok(config->timeout_ms) || config->shot_width == 0u || config->shot_height == 0u) {
        return false;
    }
    return guestmon_valid_socket_path(config->socket_path) && guestmon_valid_shots_dir(config->shots_dir);
}

static bool guestmon_past_shots(const ports_kfs_dirent_t *entry) {
    size_t compared = entry->name_len < GUESTMON_SHOT_PREFIX_BYTES ? entry->name_len : GUESTMON_SHOT_PREFIX_BYTES;
    return memcmp(entry->name, "shot-", compared) > 0;
}

static int32_t guestmon_sweep_page(guestmon *driver, uint32_t count) {
    ports_kfs_t shots = driver->config.shots;
    for (uint32_t idx = 0u; idx < count; idx++) {
        const ports_kfs_dirent_t *entry = &driver->listing[idx];
        core_str_t name = {entry->name, entry->name_len};
        if (entry->name_len > PORTS_KFS_NAME_MAX || guestmon_past_shots(entry)) {
            return 1;
        }
        if (!guestmon_is_shot_name(entry->name, entry->name_len)) {
            continue;
        }
        ports_kfs_err_t removed = shots.ops->remove(shots.ctx, name);
        if (removed != PORTS_KFS_OK && removed != PORTS_KFS_E_NOT_FOUND) {
            return -1;
        }
    }
    return 0;
}

static bool guestmon_sweep_shots(guestmon *driver) {
    ports_kfs_t shots = driver->config.shots;
    char after[PORTS_KFS_NAME_MAX + 1u];
    core_str_t from = {after, sizeof guestmon_sweep_from - 1u};
    bool more = true;
    memcpy(after, guestmon_sweep_from, sizeof guestmon_sweep_from);
    while (more) {
        uint32_t count = 0u;
        if (shots.ops->list(shots.ctx, from, (ports_kfs_page_t){driver->listing, GUESTMON_LISTING_CAP, &count, &more}) != PORTS_KFS_OK)
            return false;
        if (count == 0u || count > GUESTMON_LISTING_CAP)
            return count == 0u && !more;
        int32_t page = guestmon_sweep_page(driver, count);
        if (page != 0)
            return page > 0;
        from.len = driver->listing[count - 1u].name_len;
        memcpy(after, driver->listing[count - 1u].name, from.len);
    }
    return true;
}

static void guestmon_copy_paths(guestmon *driver, const guestmon_config *config) {
    memcpy(driver->socket_path, config->socket_path.ptr, config->socket_path.len);
    driver->socket_path[config->socket_path.len] = '\0';
    driver->socket_path_len = config->socket_path.len;
    driver->config.socket_path = (core_str_t){driver->socket_path, driver->socket_path_len};
    memcpy(driver->shots_dir, config->shots_dir.ptr, config->shots_dir.len);
    driver->shots_dir[config->shots_dir.len] = '\0';
    driver->shots_dir_len = config->shots_dir.len;
    driver->config.shots_dir = (core_str_t){driver->shots_dir, driver->shots_dir_len};
}

bool guestmon_init(guestmon *driver, const guestmon_config *config) {
    if (driver == NULL) {
        return false;
    }
    memset(driver, 0, offsetof(guestmon, shot_buf));
    if (!guestmon_config_valid(config)) {
        return false;
    }
    driver->config = *config;
    guestmon_copy_paths(driver, config);
    driver->timeout_ms = config->timeout_ms == 0u ? GUESTMON_TIMEOUT_DEFAULT_MS : config->timeout_ms;
    driver->inlet = (drv_inlet){.host = config->host, .bytes = driver->held, .capacity = GUESTMON_RESULT_MAX_BYTES};
    if (!guestmon_sweep_shots(driver)) {
        memset(driver, 0, offsetof(guestmon, shot_buf));
        return false;
    }
    driver->ready = true;
    return true;
}

static const drv_ops guestmon_ops = {.take = guestmon_take, .idle_ms = guestmon_idle_ms,
                                     .turn = guestmon_turn, .busy = guestmon_busy};

drv guestmon_driver(guestmon *driver) {
    return (drv){.self = driver, .ops = &guestmon_ops, .inlet = NULL};
}

guestmon_state guestmon_session_state(const guestmon *driver) {
    return driver != NULL && driver->ready ? driver->state : GUESTMON_ST_DOWN;
}

bool guestmon_in_flight(const guestmon *driver) {
    return driver != NULL && driver->ready && driver->flight.active;
}

guestmon_counts guestmon_get_counts(const guestmon *driver) {
    guestmon_counts empty;
    memset(&empty, 0, sizeof empty);
    return driver != NULL && driver->ready ? driver->counts : empty;
}
