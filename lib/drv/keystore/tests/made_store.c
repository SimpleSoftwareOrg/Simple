#include "lib/drv/keystore/tests/made_store.h"

#include <errno.h>
#include <string.h>

#include "lib/base/core/buf.h"

enum { MADE_DRIP_MS = 40, MADE_TRICKLE_MS = 5, MADE_BODY_BYTES = 200000, MADE_CHUNK_BYTES = 37, MADE_HEAD_BYTES = 1024 };

const char made_role[] = "made-up-role-4711";
const char made_secret[] = "made-up-sign-in-9f8e7d6c5b";
const char made_token[MADE_TOKEN_BYTES] =
    "b.made-up-token-AAECAwQFBgcICQR-DtrGmC2mqnXUEvX3NdjCRQMAAfPT8Pj82QPeMQcdoMtpahuY"
    "saomq0Jxf6jJzBhGgFMb-UpHjFiIrl63bVDaf32dN3L37kKL5z8ScMm1uvoHOrj6qH0QJ7USGzOrnAE";

static char made_body[MADE_BODY_BYTES * 2];

void made_store_init(made_store *made, simclock_t *clock) {
    memset(made, 0, sizeof *made);
    made->clock = clock;
    made->piece = UINT32_MAX;
    made->token = made_token;
}

static uint64_t made_now(const made_store *made) {
    ports_clock_t clock = simclock_port(made->clock);
    return clock.ops->now_ms(clock.ctx);
}

static bool interrupted(const made_store *made, bool *cut) {
    *cut = made->interrupts && !*cut;
    return *cut;
}

static int64_t made_socket(void *context) {
    made_store *made = context;
    if (made->no_socket) return -EMFILE;
    made->open++;
    made->ask_len = 0;
    made->answer_len = 0;
    made->answer_sent = 0;
    made->napped = 0;
    made->answers = false;
    made->now = MADE_WELL;
    return 7;
}

static int64_t made_connect(void *context, int descriptor, const char *path) {
    made_store *made = context;
    if (descriptor != 7 || strcmp(path, "/made/up/store.sock") != 0) made->bad_asks++;
    return made->down ? -ECONNREFUSED : 0;
}

static bool ask_has(const made_store *made, const char *text) {
    return core_str_find((core_str_t){made->ask, made->ask_len}, core_str_from_cstr(text)) != SIZE_MAX;
}

static bool ask_begins(const made_store *made, const char *text) {
    return core_str_starts_with((core_str_t){made->ask, made->ask_len}, core_str_from_cstr(text));
}

static void put(core_buf_t *buf, const char *text) { core_buf_put_str(buf, core_str_from_cstr(text)); }

static uint32_t put_seal(made_store *made, core_buf_t *body) {
    put(body, "{\"type\":\"shamir\",\"initialized\":true,\"sealed\":");
    put(body, made->sealed ? "true" : "false");
    put(body, ",\"t\":1,\"n\":1,\"version\":\"2.7.4\"}");
    return 200;
}

static uint32_t put_login(made_store *made, core_buf_t *body) {
    bool right = ask_has(made, made_role) && ask_has(made, made_secret) && ask_has(made, "\r\nContent-Length: ");
    if (!right || made->refuses_login) {
        put(body, "{\"errors\":[\"invalid role or secret ID\"]}");
        return 400;
    }
    put(body, "{\"request_id\":\"made-up\",\"data\":null,\"auth\":{\"client_token\":\"");
    put(body, made->token);
    put(body, "\",\"accessor\":\"\",\"policies\":[\"program\"],\"lease_duration\":60}}");
    return 200;
}

static const made_entry *entry_asked(const made_store *made, const char *folder) {
    for (size_t index = 0; index < MADE_ENTRIES; index++) {
        const char *path = made->entries[index].path;
        size_t head = strlen("GET ") + strlen(folder);
        if (path == NULL || !ask_begins(made, "GET ") || made->ask_len <= head + strlen(path)) continue;
        if (memcmp(made->ask + strlen("GET "), folder, strlen(folder)) != 0) continue;
        if (memcmp(made->ask + head, path, strlen(path)) == 0 && made->ask[head + strlen(path)] == ' ') return &made->entries[index];
    }
    return NULL;
}

static uint32_t refuse(const made_store *made, const made_entry *entry, core_buf_t *body) {
    if (!ask_has(made, "X-Vault-Token: ") || !ask_has(made, made_token) || entry == NULL || entry->refused) {
        put(body, "{\"errors\":[\"1 error occurred:\\n\\t* permission denied\\n\\n\"]}");
        return 403;
    }
    if (entry->there) return 0;
    put(body, "{\"errors\":[]}");
    return 404;
}

static void put_notes(const made_store *made, core_buf_t *body) {
    if (!made->notes) {
        put(body, "null");
        return;
    }
    put(body, "{\"version\":\"99\",\"note\":\"");
    for (size_t index = 0; index < MADE_NOTE_BYTES; index++) core_buf_put_char(body, 'n');
    put(body, "\"}");
}

static uint32_t put_version(const made_store *made, core_buf_t *body) {
    const made_entry *entry = entry_asked(made, "/v1/posting/metadata/");
    uint32_t refused = refuse(made, entry, body);
    if (refused != 0) return refused;
    put(body, "{\"data\":{\"current_version\":");
    core_buf_put_u64(body, entry->version);
    put(body, ",\"custom_metadata\":");
    put_notes(made, body);
    put(body, ",\"versions\":{\"");
    core_buf_put_u64(body, entry->version);
    put(body, entry->deleted ? "\":{\"deletion_time\":\"2026-12-28T20:00:00Z\",\"destroyed\":false}}}}"
                             : "\":{\"deletion_time\":\"\",\"destroyed\":false}}}}");
    return 200;
}

static uint32_t put_value(const made_store *made, core_buf_t *body) {
    const made_entry *entry = entry_asked(made, "/v1/posting/data/");
    uint32_t refused = refuse(made, entry, body);
    if (refused != 0) return refused;
    put(body, "{\"data\":{\"data\":");
    put(body, entry->deleted ? "null" : "{\"value\":\"");
    if (!entry->deleted) {
        put(body, entry->value);
        put(body, "\"}");
    }
    put(body, ",\"metadata\":{\"version\":1}}}");
    return entry->deleted ? 404 : 200;
}

static made_kind kind_asked(const made_store *made) {
    if (ask_begins(made, "GET /v1/sys/seal-status ")) return MADE_SEAL;
    if (ask_begins(made, "POST /v1/auth/approle/login ")) return MADE_LOGIN;
    return ask_begins(made, "GET /v1/posting/metadata/") ? MADE_VERSION : MADE_VALUE;
}

static uint32_t put_fault(made_fault fault, core_buf_t *body, uint32_t status) {
    if (fault == MADE_NOT_JSON) {
        core_buf_truncate(body, core_buf_len(body) / 2u);
        put(body, "}<html>");
    }
    if (fault == MADE_TOO_LONG) {
        core_buf_truncate(body, core_buf_len(body) - 1u);
        put(body, ",\"more\":\"");
        while (core_buf_len(body) + MADE_HEAD_BYTES < sizeof made_body) core_buf_put_char(body, 'm');
        put(body, "\"}");
    }
    if (fault == MADE_FAILS_500) return 500;
    if (fault == MADE_ANSWERS_503) return 503;
    return fault == MADE_REFUSES_403 ? 403 : status;
}

static void answer_head(core_buf_t *whole, const made_store *made, uint32_t status, size_t len) {
    put(whole, made->now == MADE_NOT_HTTP ? "SSH-2.0 " : "HTTP/1.1 ");
    core_buf_put_u64(whole, status);
    put(whole, " Made Up\r\nCache-Control: no-store\r\nContent-Type: application/json\r\n");
    if (made->chunked) {
        put(whole, "Transfer-Encoding: chunked\r\n\r\n");
        return;
    }
    put(whole, "Content-Length: ");
    core_buf_put_u64(whole, len);
    put(whole, "\r\n\r\n");
}

static void put_chunks(core_buf_t *whole, core_str_t body) {
    static const char digits[] = "0123456789abcdef";
    for (size_t offset = 0; offset < body.len; offset += MADE_CHUNK_BYTES) {
        size_t left = body.len - offset;
        size_t len = left < MADE_CHUNK_BYTES ? left : MADE_CHUNK_BYTES;
        core_buf_put_char(whole, digits[len / 16u]);
        core_buf_put_char(whole, digits[len % 16u]);
        put(whole, "\r\n");
        core_buf_put(whole, body.ptr + offset, len);
        put(whole, "\r\n");
    }
    put(whole, "0\r\n\r\n");
}

static uint32_t body_of(made_store *made, made_kind kind, core_buf_t *body) {
    if (kind == MADE_SEAL) return put_seal(made, body);
    if (made->sealed) {
        put(body, "{\"errors\":[\"Vault is sealed\"]}");
        return 503;
    }
    if (kind == MADE_LOGIN) return put_login(made, body);
    return kind == MADE_VERSION ? put_version(made, body) : put_value(made, body);
}

static size_t answer_bytes(const made_store *made, size_t head, size_t whole) {
    if (made->now == MADE_CUT_HEAD) return head / 2u;
    if (made->now == MADE_CUT_BODY) return whole - 1u;
    return made->now == MADE_CLOSED ? 0 : whole;
}

static uint32_t begin_answer(made_store *made, core_buf_t *body) {
    made_kind kind = kind_asked(made);
    made->answers = true;
    made->asked[kind]++;
    made->now = made->fault != MADE_WELL && made->fault_at == kind ? made->fault : MADE_WELL;
    return put_fault(made->now, body, body_of(made, kind, body));
}

static void answer(made_store *made) {
    core_buf_t whole;
    core_buf_t body;
    uint32_t status;
    size_t head;
    (void)core_buf_init(&body, made_body, sizeof made_body);
    (void)core_buf_init(&whole, made->answer, sizeof made->answer);
    status = begin_answer(made, &body);
    answer_head(&whole, made, status, core_buf_len(&body));
    head = core_buf_len(&whole);
    if (made->chunked) put_chunks(&whole, core_buf_str(&body));
    else core_buf_put_str(&whole, core_buf_str(&body));
    if (core_buf_overflow(&whole) || core_buf_overflow(&body)) made->bad_asks++;
    made->answer_len = answer_bytes(made, head, core_buf_len(&whole));
    made->ready_ms = made_now(made) + made->slow_ms;
}

static bool nap(made_store *made) {
    if (made->napped >= made->naps) {
        made->napped = 0;
        return false;
    }
    made->napped++;
    return true;
}

static bool ask_is_whole(const made_store *made) {
    if (!ask_has(made, "\r\n\r\n")) return false;
    return !ask_begins(made, "POST ") || (made->ask[made->ask_len - 1u] == '}');
}

static int64_t made_send(void *context, int descriptor, const void *bytes, size_t len) {
    made_store *made = context;
    size_t part = len < made->piece ? len : made->piece;
    made->steps++;
    if (interrupted(made, &made->cut_send)) return -EINTR;
    if (descriptor != 7 || made->answers || part > sizeof made->ask - made->ask_len) return -EPIPE;
    if (nap(made)) return -EAGAIN;
    memcpy(made->ask + made->ask_len, bytes, part);
    made->ask_len += part;
    if (ask_is_whole(made)) answer(made);
    return (int64_t)part;
}

static bool drips(made_store *made) {
    if (made->now != MADE_DRIPS || made->napped != 0) return false;
    made->dripped = !made->dripped;
    if (made->dripped) simclock_advance(made->clock, MADE_DRIP_MS);
    return made->dripped;
}

static size_t part_of(const made_store *made, size_t cap) {
    size_t part = made->answer_len - made->answer_sent;
    if (made->now == MADE_DRIPS || made->now == MADE_TRICKLES) part = 1;
    if (made->now == MADE_READ_BREAKS) part = part / 2u + 1u;
    if (part > cap) part = cap;
    return part < made->piece ? part : made->piece;
}

static bool is_quiet(made_store *made) { return made->now == MADE_SILENT || made_now(made) < made->ready_ms || nap(made); }

static int64_t recv_part(made_store *made, void *bytes, size_t cap) {
    size_t part;
    if (made->answer_sent == made->answer_len) return 0;
    if (made->now == MADE_READ_BREAKS && made->answer_sent > 0) return -ECONNRESET;
    if (drips(made)) return -EAGAIN;
    if (made->now == MADE_TRICKLES) simclock_advance(made->clock, MADE_TRICKLE_MS);
    part = part_of(made, cap);
    memcpy(bytes, made->answer + made->answer_sent, part);
    made->answer_sent += part;
    return (int64_t)part;
}

static int64_t made_recv(void *context, int descriptor, void *bytes, size_t cap) {
    made_store *made = context;
    made->steps++;
    if (interrupted(made, &made->cut_recv)) return -EINTR;
    if (descriptor != 7 || !made->answers) return -ENOTCONN;
    return is_quiet(made) ? -EAGAIN : recv_part(made, bytes, cap);
}

static int64_t made_close(void *context, int descriptor) {
    made_store *made = context;
    if (descriptor != 7 || made->open == 0) made->bad_asks++;
    else made->open--;
    memset(made->ask, 0, sizeof made->ask);
    return 0;
}

static int64_t made_wait(void *context, int descriptor, bool want_write, uint32_t timeout_ms) {
    made_store *made = context;
    uint64_t left = made->answers && made->ready_ms > made_now(made) ? made->ready_ms - made_now(made) : 1;
    (void)want_write;
    if (descriptor != 7) return -EBADF;
    if (interrupted(made, &made->cut_wait)) return -EINTR;
    if (made->now == MADE_SILENT || left > timeout_ms) {
        simclock_advance(made->clock, timeout_ms);
        return 0;
    }
    simclock_advance(made->clock, left);
    return 1;
}

const punix_sys_t made_sys = {.socket = made_socket, .connect = made_connect, .recv = made_recv, .send = made_send,
                              .close = made_close, .wait_fd = made_wait};
