#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/root/tests/fixture.h"
#include "lib/drv/root/tests/root_hooks_app.h"
#include "lib/fmt/hmac/hmac.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"

enum {
    ROOT_HOOKS_TEST_LISTENER = 3,
    ROOT_HOOKS_TEST_CLIENT = 10,
    ROOT_HOOKS_TEST_PORT = 18091,
    ROOT_HOOKS_TEST_TURNS = 8,
    ROOT_HOOKS_TEST_REQUEST_BYTES = 512,
    ROOT_HOOKS_TEST_ANSWER_BYTES = 1024,
    ROOT_HOOKS_TEST_BLOB_FILES = 16,
    ROOT_HOOKS_TEST_BLOB_BYTES = 16 * 1024 * 1024,
    ROOT_HOOKS_TEST_BLOB_STORAGE = ROOT_HOOKS_TEST_BLOB_BYTES + 64 * 1024
};

typedef struct root_hooks_test_peer {
    const char *request;
    size_t request_len;
    size_t taken;
    char answer[ROOT_HOOKS_TEST_ANSWER_BYTES];
    size_t answer_len;
    uint16_t bound_port;
    bool waiting;
    bool open;
    bool listener_open;
    uint32_t listens;
    uint32_t accepts;
    uint32_t listener_closes;
    uint32_t client_closes;
} root_hooks_test_peer;

static root_hooks_test_peer root_hooks_test_connection;
static char root_hooks_test_request_bytes[ROOT_HOOKS_TEST_REQUEST_BYTES];
static plis_t root_hooks_test_listener;
static _Alignas(16) unsigned char root_hooks_test_blob_storage[ROOT_HOOKS_TEST_BLOB_STORAGE];

static const uint8_t ROOT_HOOKS_TEST_PAGE_SECRET[] = "fixture-page-secret-0001";
static const uint8_t ROOT_HOOKS_TEST_BODY[] = "{\"object\":\"page\",\"entry\":[]}";

static const char ROOT_HOOKS_TEST_CREDENTIALS[] =
    "ACCESS_ISSUER=https://issuer.example\n"
    "ACCESS_AUDIENCE=demo-audience\n"
    "ACCESS_READER_CLIENT_ID=demo-reader\n"
    "ACCESS_MODE=enforce\n"
    "PAGE_SECRET=fixture-page-secret-0001\n"
    "PAGE_TOKEN=fixture-page-token-0001\n"
    "INSTAGRAM_SECRET=fixture-instagram-secret-0001\n"
    "INSTAGRAM_TOKEN=fixture-instagram-token-0001\n";

static const char *const ROOT_HOOKS_TEST_WITH_FLAG[] = {
    "demo", "serve", "--dir", "/srv/demo", "--port", "8080", "--credentials", "/etc/demo/credentials",
    "--hooks-port", "18091"};
static const char *const ROOT_HOOKS_TEST_WITHOUT_FLAG[] = {
    "demo", "serve", "--dir", "/srv/demo", "--port", "8080", "--credentials", "/etc/demo/credentials"};

static int64_t root_hooks_test_socket(void *context) {
    (void)context;
    root_hooks_test_connection.listener_open = true;
    return ROOT_HOOKS_TEST_LISTENER;
}

static int64_t root_hooks_test_reuse(void *context, int handle) {
    (void)context;
    (void)handle;
    return 0;
}

static int64_t root_hooks_test_bind(void *context, int handle, const uint8_t address[4], uint16_t port) {
    (void)context;
    (void)handle;
    if (address[0] != 127 || address[1] != 0 || address[2] != 0 || address[3] != 1) return -EADDRNOTAVAIL;
    root_hooks_test_connection.bound_port = port;
    return 0;
}

static int64_t root_hooks_test_listen(void *context, int handle, int backlog) {
    (void)context;
    (void)handle;
    (void)backlog;
    root_hooks_test_connection.listens++;
    return 0;
}

static int64_t root_hooks_test_name(void *context, int handle, uint16_t *port) {
    (void)context;
    (void)handle;
    *port = root_hooks_test_connection.bound_port;
    return 0;
}

static int64_t root_hooks_test_accept(void *context, int handle) {
    (void)context;
    if (handle != ROOT_HOOKS_TEST_LISTENER || !root_hooks_test_connection.waiting) return -EAGAIN;
    root_hooks_test_connection.waiting = false;
    root_hooks_test_connection.open = true;
    root_hooks_test_connection.accepts++;
    return ROOT_HOOKS_TEST_CLIENT;
}

static int64_t root_hooks_test_recv(void *context, int handle, void *buffer, size_t capacity) {
    size_t left;
    size_t give;
    (void)context;
    if (handle != ROOT_HOOKS_TEST_CLIENT || !root_hooks_test_connection.open) return -EBADF;
    left = root_hooks_test_connection.request_len - root_hooks_test_connection.taken;
    give = left < capacity ? left : capacity;
    if (give == 0) return -EAGAIN;
    memcpy(buffer, root_hooks_test_connection.request + root_hooks_test_connection.taken, give);
    root_hooks_test_connection.taken += give;
    return (int64_t)give;
}

static int64_t root_hooks_test_send(void *context, int handle, const void *buffer, size_t length) {
    size_t room;
    size_t give;
    (void)context;
    if (handle != ROOT_HOOKS_TEST_CLIENT || !root_hooks_test_connection.open) return -EBADF;
    room = sizeof root_hooks_test_connection.answer - 1u - root_hooks_test_connection.answer_len;
    give = length < room ? length : room;
    if (give == 0) return -EAGAIN;
    memcpy(root_hooks_test_connection.answer + root_hooks_test_connection.answer_len, buffer, give);
    root_hooks_test_connection.answer_len += give;
    root_hooks_test_connection.answer[root_hooks_test_connection.answer_len] = '\0';
    return (int64_t)give;
}

static int64_t root_hooks_test_close(void *context, int handle) {
    (void)context;
    if (handle == ROOT_HOOKS_TEST_LISTENER) {
        root_hooks_test_connection.listener_open = false;
        root_hooks_test_connection.listener_closes++;
        return 0;
    }
    if (handle != ROOT_HOOKS_TEST_CLIENT) return -EBADF;
    if (root_hooks_test_connection.open) root_hooks_test_connection.client_closes++;
    root_hooks_test_connection.open = false;
    return 0;
}

static int64_t root_hooks_test_wait(void *context, const int32_t *handles, size_t count, uint32_t timeout_ms) {
    (void)context;
    (void)handles;
    (void)count;
    (void)timeout_ms;
    return 0;
}

static int64_t root_hooks_test_wait_one(void *context, int32_t handle, bool writing, uint32_t timeout_ms) {
    (void)context;
    (void)handle;
    (void)writing;
    (void)timeout_ms;
    return 0;
}

static const plis_sys_t *root_hooks_test_net(void) {
    static const plis_sys_t table = {root_hooks_test_socket, root_hooks_test_reuse, root_hooks_test_bind,
                                     root_hooks_test_listen, root_hooks_test_name,  root_hooks_test_accept,
                                     root_hooks_test_recv,   root_hooks_test_send,  root_hooks_test_close,
                                     root_hooks_test_wait,   root_hooks_test_wait_one};
    return &table;
}

static bool root_hooks_test_signature(char *signature) {
    static const char hex[] = "0123456789abcdef";
    uint8_t tag[32];
    if (!hmac_sha256((hmac_bytes_t){ROOT_HOOKS_TEST_PAGE_SECRET, sizeof ROOT_HOOKS_TEST_PAGE_SECRET - 1u},
                     (hmac_bytes_t){ROOT_HOOKS_TEST_BODY, sizeof ROOT_HOOKS_TEST_BODY - 1u}, tag)) {
        return false;
    }
    for (size_t index = 0; index < sizeof tag; index++) {
        signature[index * 2u] = hex[tag[index] >> 4];
        signature[index * 2u + 1u] = hex[tag[index] & 15u];
    }
    signature[64] = '\0';
    return true;
}

static size_t root_hooks_test_post(void) {
    char signature[65];
    int written;
    if (!root_hooks_test_signature(signature)) return 0;
    written = snprintf(root_hooks_test_request_bytes, sizeof root_hooks_test_request_bytes,
                       "POST /hooks/page HTTP/1.1\r\nContent-Length: %zu\r\nX-Hub-Signature-256: sha256=%s\r\n\r\n",
                       sizeof ROOT_HOOKS_TEST_BODY - 1u, signature);
    if (written <= 0 || (size_t)written + sizeof ROOT_HOOKS_TEST_BODY > sizeof root_hooks_test_request_bytes) return 0;
    memcpy(root_hooks_test_request_bytes + written, ROOT_HOOKS_TEST_BODY, sizeof ROOT_HOOKS_TEST_BODY - 1u);
    return (size_t)written + sizeof ROOT_HOOKS_TEST_BODY - 1u;
}

static bool root_hooks_test_prepare(bool client) {
    root_fx_reset();
    root_hooks_app_reset();
    memset(&root_hooks_test_connection, 0, sizeof root_hooks_test_connection);
    if (!plis_init(&root_hooks_test_listener, root_hooks_test_net(), NULL)) return false;
    if (!simfs_init(&drv_root_fx_blob_fs,
                    (simfs_storage){root_hooks_test_blob_storage, sizeof root_hooks_test_blob_storage},
                    ROOT_HOOKS_TEST_BLOB_FILES, ROOT_HOOKS_TEST_BLOB_BYTES)) {
        return false;
    }
    if (!fx_write_credentials(ROOT_HOOKS_TEST_CREDENTIALS)) return false;
    fx_world.hooks_listener = &root_hooks_test_listener;
    fx_set_application(root_hooks_app_with_front());
    fx_bindings[fx_config.binding_count++] = (root_binding){.system = ROOT_HOOKS_APP_SYSTEM,
                                                           .kind = ROOT_HOOKS_APP_KIND_HOOK,
                                                           .driver = ROOT_DRIVER_HOOKS};
    if (!client) return true;
    root_hooks_test_connection.request_len = root_hooks_test_post();
    if (root_hooks_test_connection.request_len == 0) return false;
    root_hooks_test_connection.request = root_hooks_test_request_bytes;
    root_hooks_test_connection.waiting = true;
    return true;
}

static int32_t root_hooks_test_run(bool with_flag) {
    fx_turns_left = ROOT_HOOKS_TEST_TURNS;
    if (with_flag) {
        return fx_run_words(ROOT_HOOKS_TEST_WITH_FLAG, (int32_t)(sizeof ROOT_HOOKS_TEST_WITH_FLAG /
                                                                 sizeof ROOT_HOOKS_TEST_WITH_FLAG[0]));
    }
    return fx_run_words(ROOT_HOOKS_TEST_WITHOUT_FLAG, (int32_t)(sizeof ROOT_HOOKS_TEST_WITHOUT_FLAG /
                                                                    sizeof ROOT_HOOKS_TEST_WITHOUT_FLAG[0]));
}

static void t_root_hooks_flag_closed_port_without_flag(ctest_t *test) {
    CHECK(test, root_hooks_test_prepare(true));
    CHECK_EQ_I64(test, root_hooks_test_run(false), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, root_hooks_test_connection.listens, 0);
    CHECK_EQ_U64(test, root_hooks_test_connection.accepts, 0);
    CHECK_EQ_U64(test, root_hooks_test_connection.bound_port, 0);
    CHECK(test, root_hooks_test_connection.waiting);
    CHECK(test, fx_memory.hooks.server.config.host == NULL);
    CHECK(test, !fx_memory.hooks.listening);
    CHECK(test, !fx_said("serving hooks"));
    CHECK_EQ_U64(test, root_hooks_app_book_state()->hooks, 0);
}

static void root_hooks_test_check_connection(ctest_t *test) {
    CHECK(test, !root_hooks_test_connection.open);
    CHECK(test, !root_hooks_test_connection.listener_open);
    CHECK(test, strncmp(root_hooks_test_connection.answer, "HTTP/1.1 200 OK\r\n", 17) == 0);
    CHECK(test, strstr(root_hooks_test_connection.answer, "Connection: close\r\n") != NULL);
}

static void root_hooks_test_check_body(ctest_t *test, const root_hooks_app_book *book) {
    const unsigned char *stored;
    uint32_t stored_bytes = 0;
    stored = blobs_window(&fx_memory.stores, book->last_hook.blob_hash, &stored_bytes);
    CHECK(test, stored != NULL && stored_bytes == sizeof ROOT_HOOKS_TEST_BODY - 1u);
    CHECK(test, stored == NULL || memcmp(stored, ROOT_HOOKS_TEST_BODY, stored_bytes) == 0);
}

static void t_root_hooks_flag_accepts_one_and_closes(ctest_t *test) {
    const root_hooks_app_book *book;
    CHECK(test, root_hooks_test_prepare(true));
    CHECK_EQ_I64(test, root_hooks_test_run(true), ROOT_EXIT_OK);
    CHECK(test, fx_said("serving hooks on http://127.0.0.1:18091/hooks/page and /hooks/instagram"));
    CHECK_EQ_U64(test, root_hooks_test_connection.bound_port, ROOT_HOOKS_TEST_PORT);
    CHECK_EQ_U64(test, root_hooks_test_connection.listens, 1);
    CHECK_EQ_U64(test, root_hooks_test_connection.accepts, 1);
    CHECK_EQ_U64(test, root_hooks_test_connection.listener_closes, 1);
    CHECK_EQ_U64(test, root_hooks_test_connection.client_closes, 1);
    root_hooks_test_check_connection(test);
    book = root_hooks_app_book_state();
    CHECK_EQ_U64(test, book->hooks, 1);
    CHECK_EQ_U64(test, book->stored, 1);
    CHECK_EQ_U64(test, book->last_hook.byte_count, sizeof ROOT_HOOKS_TEST_BODY - 1u);
    CHECK_EQ_U64(test, book->last_hook.arrived_utc, FX_WALL_SECONDS);
    CHECK_EQ_U64(test, book->last_hook.product, HOOKS_RECEIVED_PRODUCT_PAGE);
    root_hooks_test_check_body(test, book);
    CHECK(test, !fx_memory.hooks.listening);
}

CTEST_SUITE("root_hooks",
            {"flag_closed_port_without_flag", t_root_hooks_flag_closed_port_without_flag},
            {"flag_accepts_one_and_closes", t_root_hooks_flag_accepts_one_and_closes})
