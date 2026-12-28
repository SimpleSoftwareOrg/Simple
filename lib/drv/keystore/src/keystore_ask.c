#include <string.h>

#include "lib/drv/keystore/src/keystore_internal.h"

static const char LARGE_LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static const char SMALL_LETTERS[] = "abcdefghijklmnopqrstuvwxyz";
static const char LOGIN_BEGIN[] = "{\"role_id\":\"";
static const char LOGIN_MIDDLE[] = "\",\"secret_id\":\"";
static const char LOGIN_END[] = "\"}";

static void put(core_buf_t *ask, const char *text) { core_buf_put_str(ask, core_str_from_cstr(text)); }

static char entry_letter(char letter) {
    const char *found = letter == '\0' ? NULL : strchr(LARGE_LETTERS, letter);
    if (found != NULL) return SMALL_LETTERS[found - LARGE_LETTERS];
    return letter == '_' ? '-' : letter;
}

static void put_entry(core_buf_t *ask, const char *name) {
    for (size_t index = 0; name[index] != '\0'; index++) core_buf_put_char(ask, entry_letter(name[index]));
}

static void put_common(core_buf_t *ask) { put(ask, " HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n"); }

static void put_login(const keystore *store, core_buf_t *ask) {
    const keystore_config *config = &store->config;
    size_t len = sizeof LOGIN_BEGIN + sizeof LOGIN_MIDDLE + sizeof LOGIN_END - 3u + config->role.len + config->secret.len;
    put(ask, "POST /v1/auth/approle/login");
    put_common(ask);
    put(ask, "Content-Type: application/json\r\nContent-Length: ");
    core_buf_put_u64(ask, len);
    put(ask, "\r\n\r\n");
    put(ask, LOGIN_BEGIN);
    core_buf_put_str(ask, config->role);
    put(ask, LOGIN_MIDDLE);
    core_buf_put_str(ask, config->secret);
    put(ask, LOGIN_END);
}

static void put_read(const keystore *store, core_buf_t *ask) {
    put(ask, "GET /v1/");
    core_buf_put_str(ask, store->config.folder);
    put(ask, store->job.stage == KEYSTORE_ASK_VERSION ? "/metadata/" : "/data/");
    put_entry(ask, store->config.rules[store->job.row].name);
    put_common(ask);
    put(ask, "X-Vault-Token: ");
    core_buf_put(ask, store->token, store->token_len);
    put(ask, "\r\n\r\n");
}

bool keystore_ask_build(keystore *store) {
    core_buf_t ask;
    if (!core_buf_init(&ask, store->wire.ask, sizeof store->wire.ask)) return false;
    if (store->job.stage == KEYSTORE_ASK_TOKEN) put_login(store, &ask);
    if (store->job.stage == KEYSTORE_ASK_VERSION || store->job.stage == KEYSTORE_ASK_VALUE) put_read(store, &ask);
    if (store->job.stage == KEYSTORE_ASK_SEAL) {
        put(&ask, "GET /v1/sys/seal-status");
        put_common(&ask);
        put(&ask, "\r\n");
    }
    store->wire.ask_len = core_buf_len(&ask);
    return !core_buf_overflow(&ask) && store->wire.ask_len > 0;
}
