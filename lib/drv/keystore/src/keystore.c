#include <errno.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/keystore/src/keystore_internal.h"

enum { SOCKET_LEAST = 2 };

static void *(*const volatile forget_with)(void *, int, size_t) = memset;

void keystore_forget(void *bytes, size_t len) {
    if (bytes != NULL && len > 0) (void)forget_with(bytes, 0, len);
}

uint64_t keystore_now(const keystore *store) { return store->config.mono.ops->now_ms(store->config.mono.ctx); }

static bool plain_byte(unsigned char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9') || byte == '-';
}

static bool plain_text(core_str_t text, size_t most) {
    if (text.ptr == NULL || text.len == 0 || text.len > most) return false;
    for (size_t index = 0; index < text.len; index++) {
        if (!plain_byte((unsigned char)text.ptr[index])) return false;
    }
    return true;
}

static bool socket_ok(core_str_t path) {
    if (path.ptr == NULL || path.len < SOCKET_LEAST || path.len > KEYSTORE_SOCKET_MAX || path.ptr[0] != '/') return false;
    return memchr(path.ptr, 0, path.len) == NULL;
}

static bool sys_ok(const punix_sys_t *sys) {
    return sys != NULL && sys->socket != NULL && sys->connect != NULL && sys->recv != NULL && sys->send != NULL &&
           sys->close != NULL && sys->wait_fd != NULL;
}

static bool ports_ok(const keystore_config *config) {
    return config->host != NULL && config->events.write != NULL && config->mono.ops != NULL && config->wall.ops != NULL;
}

static bool config_ok(const keystore_config *config) {
    return ports_ok(config) && sys_ok(config->sys) && socket_ok(config->socket) &&
           plain_text(config->folder, KEYSTORE_FOLDER_MAX) && plain_text(config->role, KEYSTORE_LOGIN_MAX) &&
           plain_text(config->secret, KEYSTORE_LOGIN_MAX) && config->rule_count > 0 &&
           keybook_rules_ok(config->rules, config->rule_count);
}

bool keystore_init(keystore *store, const keystore_config *config) {
    if (store == NULL) return false;
    keystore_forget(store, sizeof *store);
    store->wire.descriptor = -1;
    if (config == NULL || !config_ok(config)) return false;
    store->config = *config;
    memcpy(store->socket, config->socket.ptr, config->socket.len);
    store->inlet = (drv_inlet){.host = config->host, .bytes = store->held, .capacity = sizeof store->held};
    store->clockwork.keys_due = true;
    store->clockwork.pause_ms = 1;
    return true;
}

static uint32_t row_of(const keystore *store, core_str_t name) {
    uint32_t row = 0;
    while (row < store->config.rule_count && !core_str_eq(name, core_str_from_cstr(store->config.rules[row].name))) row++;
    return row;
}

bool keystore_serves(const keystore *store, core_str_t name) {
    return store != NULL && store->config.rule_count > 0 && row_of(store, name) < store->config.rule_count;
}

static bool host_fits(const keybook_rule *rule, core_str_t host) {
    for (uint32_t index = 0; index < rule->host_count && index < KEYBOOK_HOSTS; index++) {
        if (core_str_eq(host, core_str_from_cstr(rule->hosts[index]))) return true;
    }
    return false;
}

bool keystore_allows(const keystore *store, const keystore_ask *ask) {
    return keystore_serves(store, ask->name) && host_fits(&store->config.rules[row_of(store, ask->name)], ask->host);
}

static void look_soon(keystore *store, uint64_t now) {
    if (now + KEYSTORE_SOON_MS < store->clockwork.look_ms) store->clockwork.look_ms = now + KEYSTORE_SOON_MS;
}

static void note(keystore *store, uint32_t row, keystore_rc result) {
    uint64_t now = keystore_now(store);
    if (keystore_is_gone(store, result, now)) keystore_goes_away(store);
    if (result == KEYSTORE_OK) return;
    store->seen[row] = (keystore_key){0, KEYSTORE_KEY_NOT_KNOWN};
    store->clockwork.keys_due = true;
    if (result != KEYSTORE_ABSENT && result != KEYSTORE_UNUSABLE) store->clockwork.owed = true;
    look_soon(store, now);
}

_Static_assert((KEYSTORE_HOLD_WINDOW_MS - KEYSTORE_LIMIT_MS + KEYSTORE_HOLD_AHEAD_MS) / KEYSTORE_HOLD_SHARE + KEYSTORE_LIMIT_MS <=
                   KEYSTORE_HOLD_MOST_MS,
               "fetches hold the loop longer than promised");

static bool may_hold(const keystore *store, uint64_t now) {
    return now >= store->clockwork.rest_ms && store->clockwork.held_ms <= now + KEYSTORE_HOLD_AHEAD_MS;
}

static void count_hold(keystore *store, uint64_t began) {
    uint64_t from = store->clockwork.held_ms > began ? store->clockwork.held_ms : began;
    store->clockwork.held_ms = from + (keystore_now(store) - began) * KEYSTORE_HOLD_SHARE;
}

static void wait_or_end(keystore *store) {
    const keystore_config *config = &store->config;
    uint64_t now = keystore_now(store);
    int64_t woke;
    if (now >= store->job.deadline_ms) {
        store->clockwork.rest_ms = now + KEYSTORE_REST_MS;
        keystore_job_end(store, KEYSTORE_UNREACHABLE);
        return;
    }
    woke = config->sys->wait_fd(config->sys_context, store->wire.descriptor, keystore_job_wants_write(store),
                                core_at_most_u32(store->job.deadline_ms - now, KEYSTORE_LIMIT_MS));
    if (woke < 0 && woke != -EINTR) keystore_job_end(store, KEYSTORE_UNREACHABLE);
}

static keystore_rc fetch_row(keystore *store, uint32_t row, core_buf_t *value) {
    uint64_t now = keystore_now(store);
    keystore_job job = {.stage = KEYSTORE_ASK_TOKEN, .row = row, .deadline_ms = now + KEYSTORE_LIMIT_MS, .value = value};
    if (store->job.stage != KEYSTORE_IDLE) {
        store->clockwork.look_ms = now;
        keystore_job_end(store, KEYSTORE_UNREACHABLE);
    }
    keystore_job_start(store, &job);
    while (keystore_job_run(store)) wait_or_end(store);
    count_hold(store, now);
    return store->job.ended;
}

keystore_rc keystore_fetch(keystore *store, const keystore_ask *ask, core_buf_t *value) {
    keystore_rc result;
    uint32_t row;
    if (ask == NULL || value == NULL || !keystore_allows(store, ask)) return KEYSTORE_ABSENT;
    row = row_of(store, ask->name);
    if (!may_hold(store, keystore_now(store))) {
        store->clockwork.owed = true;
        look_soon(store, keystore_now(store));
        return KEYSTORE_UNREACHABLE;
    }
    result = fetch_row(store, row, value);
    note(store, row, result);
    return result;
}

keystore_state keystore_state_of(const keystore *store) { return store == NULL ? KEYSTORE_NOT_KNOWN : store->now.state; }

void keystore_wipe(keystore *store) {
    if (store == NULL) return;
    if (store->config.sys != NULL) keystore_wire_close(store);
    keystore_forget(store, sizeof *store);
    store->wire.descriptor = -1;
}
