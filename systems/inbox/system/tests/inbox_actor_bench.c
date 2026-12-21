#include <string.h>
#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/system/tests/inbox_actor_bench.h"
enum {
    ACTOR_EVENT_FILES = 4,
    ACTOR_EVENT_DATA = 96 * 1024 * 1024,
    ACTOR_EVENT_STORE = ACTOR_EVENT_DATA + 65536,
    ACTOR_BLOB_FILES = 16,
    ACTOR_BLOB_DATA = 2 * 1024 * 1024,
    ACTOR_BLOB_STORE = ACTOR_BLOB_DATA + 65536,
    ACTOR_SECRET_FILES = 2,
    ACTOR_SECRET_DATA = 2 * CREDFILE_BYTES,
    ACTOR_SECRET_STORE = ACTOR_SECRET_DATA + 8192,
    ACTOR_HOST_MEM = 64 * 1024 * 1024,
    ACTOR_KINDS_CAP = 256,
    ACTOR_REFS_CAP = 512,
    ACTOR_INST_CAP = 24,
    ACTOR_FWD_CAP = 64,
    ACTOR_REQ_Q_CAP = 8,
    ACTOR_REQ_ROOM = 2048,
    ACTOR_BLOB_READ_CAP = 16384
};
typedef struct actor_fwd_item {
    uint16_t kind;
    uint16_t len;
    uint8_t reserved[4];
    unsigned char bytes[MAIL_SEND_WANTED_BYTES];
} actor_fwd_item;
typedef struct actor_req_item {
    ev_head head;
    uint16_t system;
    bool again;
    uint8_t reserved[5];
    unsigned char bytes[ACTOR_REQ_ROOM];
} actor_req_item;
typedef struct actor_host_room {
    evplan_kind kinds[ACTOR_KINDS_CAP];
    evplan_ref refs[ACTOR_REFS_CAP];
    evplan_instance instances[ACTOR_INST_CAP];
    _Alignas(8) unsigned char memory[ACTOR_HOST_MEM];
    _Alignas(8) unsigned char scratch[INBOX_SCRATCH_BYTES];
} actor_host_room;
static inbox_bench actor_wire;
static actor_host_room actor_room;
static simfs_t actor_event_fs;
static simfs_t actor_blob_fs;
static simfs_t actor_secret_fs;
static _Alignas(16) unsigned char actor_event_buf[ACTOR_EVENT_STORE];
static _Alignas(16) unsigned char actor_blob_buf[ACTOR_BLOB_STORE];
static _Alignas(16) unsigned char actor_secret_buf[ACTOR_SECRET_STORE];
static _Alignas(16) unsigned char actor_blob_read[ACTOR_BLOB_READ_CAP];
static _Alignas(8) unsigned char actor_raw_scan[ACTOR_EVENT_DATA];
static blobs_windows actor_windows;
static blobs actor_blobs;
static secrets actor_secrets;
static https actor_https;
static evhost actor_host;
static simclock_t actor_clock;
static rawfile_guard actor_guard;
static char actor_why[4096];
static bool actor_lock_held_flag;
static actor_fwd_item actor_fwd_queue[ACTOR_FWD_CAP];
static uint32_t actor_fwd_head;
static uint32_t actor_fwd_tail;
static actor_req_item actor_req_queue[ACTOR_REQ_Q_CAP];
static uint32_t actor_req_head;
static uint32_t actor_req_tail;
static actor_twin_state actor_twin;
static uint64_t actor_next_stream = 100U;
static uint64_t actor_delivery_seq;
static const blobs_kinds actor_blob_kinds[] = {
    {.system = 0, .part_kind = MAIL_IO_BLOB_PART, .close_kind = MAIL_IO_BLOB_CLOSE,
     .stored_kind = SOURCES_IO_BLOB_STORED, .stored_only = true},
};
static const https_kinds actor_https_kinds[] = {
    {.system = 0, .answered_kind = SOURCES_OUTCALL_ANSWERED, .stored_kind = SOURCES_IO_BLOB_STORED,
     .blob_request_kind = SOURCES_OUTCALL_REQUEST_BLOBS,
     .blob_answered_kind = SOURCES_OUTCALL_ANSWERED_BLOBS},
};
static ports_lock_err_t actor_lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    (void)context;
    (void)key;
    (void)deadline;
    if (actor_lock_held_flag) return PORTS_LOCK_E_BUSY;
    actor_lock_held_flag = true;
    return PORTS_LOCK_OK;
}
static ports_lock_err_t actor_lock_release(void *context) {
    (void)context;
    actor_lock_held_flag = false;
    return PORTS_LOCK_OK;
}
static bool actor_lock_is_held(void *context) {
    (void)context;
    return actor_lock_held_flag;
}
static const ports_lock_ops_t actor_lock_ops = {
    .acquire = actor_lock_acquire, .release = actor_lock_release, .held = actor_lock_is_held};
static uint8_t actor_u8_of_size(size_t value) {
    uint8_t out = 0U;
    size_t byte_val = value & 0xFFU;
    memcpy(&out, &byte_val, sizeof out);
    return out;
}
static uint16_t actor_u16_of_u32(uint32_t value) {
    uint16_t out = 0U;
    if (value > UINT16_MAX) return 0U;
    memcpy(&out, &value, sizeof out);
    return out;
}
static uint32_t actor_u32_of_size(size_t value) {
    uint32_t out = 0U;
    if (value > UINT32_MAX) return 0U;
    memcpy(&out, &value, sizeof out);
    return out;
}
static uint32_t actor_u32_of_i64(int64_t value) {
    uint32_t out = 0U;
    if (value < 0 || value > UINT32_MAX) return 0U;
    memcpy(&out, &value, sizeof out);
    return out;
}
static ports_random_err_t actor_rand_fill(void *context, void *out, size_t len) {
    unsigned char *dst = out;
    (void)context;
    for (size_t idx = 0U; idx < len; idx++) dst[idx] = actor_u8_of_size(idx + 1U);
    return PORTS_RANDOM_OK;
}
static const ports_random_ops_t actor_rand_ops = {.fill = actor_rand_fill};
static void actor_hex_name(const unsigned char hash[32], char name[64]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t idx = 0U; idx < 32U; idx++) {
        name[idx * 2U] = digits[hash[idx] >> 4];
        name[idx * 2U + 1U] = digits[hash[idx] & 15U];
    }
}
static const unsigned char *actor_blob_lookup(void *context, const unsigned char *hash, uint32_t *bytes) {
    ports_kfs_t files = simfs_port(&actor_blob_fs);
    char name[64];
    size_t got = 0U;
    (void)context;
    if (hash == NULL || bytes == NULL) return NULL;
    actor_hex_name(hash, name);
    if (files.ops->read_all(files.ctx, (core_str_t){name, 64}, actor_blob_read,
                            sizeof actor_blob_read, &got) != PORTS_KFS_OK) {
        return NULL;
    }
    *bytes = actor_u32_of_size(got);
    return actor_blob_read;
}
static void actor_fwd_push(uint16_t kind, const unsigned char *payload, uint32_t len) {
    actor_fwd_item *slot;
    uint32_t next = (actor_fwd_tail + 1U) % ACTOR_FWD_CAP;
    if (len > sizeof slot->bytes || next == actor_fwd_head) return;
    slot = &actor_fwd_queue[actor_fwd_tail];
    slot->kind = kind;
    slot->len = actor_u16_of_u32(len);
    memset(slot->reserved, 0, sizeof slot->reserved);
    memcpy(slot->bytes, payload, len);
    actor_fwd_tail = next;
}
static bool actor_req_push(const evhost_delivery *delivery) {
    actor_req_item *slot;
    uint32_t next = (actor_req_tail + 1U) % ACTOR_REQ_Q_CAP;
    if (delivery->head.len > sizeof slot->bytes || next == actor_req_head) return false;
    slot = &actor_req_queue[actor_req_tail];
    slot->head = delivery->head;
    slot->system = delivery->system;
    slot->again = delivery->again;
    if (delivery->head.len > 0U) memcpy(slot->bytes, delivery->payload, delivery->head.len);
    actor_req_tail = next;
    return true;
}
static bool actor_pump_req_one(void) {
    drv port = https_driver(&actor_https);
    actor_req_item *slot;
    evhost_delivery delivery;
    if (actor_req_head == actor_req_tail) return false;
    slot = &actor_req_queue[actor_req_head];
    actor_req_head = (actor_req_head + 1U) % ACTOR_REQ_Q_CAP;
    actor_delivery_seq += 1U;
    delivery = (evhost_delivery){.head = slot->head, .system = slot->system,
                                 .again = slot->again, .payload = slot->bytes};
    delivery.head.seq = actor_delivery_seq;
    return port.take(port.self, &delivery);
}
typedef struct actor_fwd_row {
    uint16_t from_kind;
    uint16_t to_kind;
} actor_fwd_row;

static uint16_t actor_forward_kind(uint16_t kind) {
    static const actor_fwd_row rows[] = {
        {SOURCES_MESSAGE_READY, MAIL_RECEIVE_MESSAGE},
        {SOURCES_MESSAGE_WINDOW, MAIL_RECEIVE_WINDOW},
        {SOURCES_RECIPIENT_BLOB, MAIL_RECIPIENT_BLOB},
        {SOURCES_RECIPIENT_BLOB_LONG, MAIL_RECIPIENT_BLOB_LONG},
        {MAIL_SEND_WANTED, SOURCES_SEND_WANTED},
        {MAIL_SEND_WANTED_LONG, SOURCES_SEND_WANTED_LONG},
        {MAIL_SEND_CANCEL, SOURCES_SEND_CANCEL},
        {SOURCES_SEND_ENDED, MAIL_SEND_ENDED},
    };
    for (size_t index = 0U; index < sizeof rows / sizeof rows[0]; index++) {
        if (kind == rows[index].from_kind) return rows[index].to_kind;
    }
    return 0U;
}

static bool actor_outlet_deliver(void *context, const evhost_delivery *delivery) {
    uint16_t kind = delivery->head.kind;
    uint16_t target = actor_forward_kind(kind);
    (void)context;
    if (kind == SOURCES_OUTCALL_REQUEST || kind == SOURCES_OUTCALL_REQUEST_BLOBS) {
        return actor_req_push(delivery);
    }
    if (target != 0U) actor_fwd_push(target, delivery->payload, delivery->head.len);
    return true;
}
static void actor_copy_str(char *dst, size_t cap, core_str_t src) {
    size_t len = src.len < cap - 1U ? src.len : cap - 1U;
    if (len > 0U) memcpy(dst, src.ptr, len);
    dst[len] = '\0';
}
static https_outcome actor_reply_script(const https_exchange *exchange, https_reply *reply,
                                        const actor_twin_script *script) {
    size_t len = script->body != NULL ? strlen(script->body) : 0U;
    reply->status = script->status;
    reply->exchanged = script->exchanged;
    reply->retry_after_s = script->retry_after_s;
    if (len > 0U && len <= exchange->capacity) {
        memcpy(exchange->answer, script->body, len);
        reply->body_len = len;
    }
    return script->outcome;
}
static void actor_twin_record_wire(const https_wire *wire) {
    actor_copy_str(actor_twin.last_method, sizeof actor_twin.last_method, wire->method);
    actor_copy_str(actor_twin.last_host, sizeof actor_twin.last_host, wire->host);
    actor_copy_str(actor_twin.last_path, sizeof actor_twin.last_path, wire->path);
    actor_copy_str(actor_twin.last_type, sizeof actor_twin.last_type, wire->content_type);
}
static void actor_twin_record_reply(const https_wire *wire) {
    actor_copy_str(actor_twin.last_reply_method, sizeof actor_twin.last_reply_method, wire->method);
    actor_copy_str(actor_twin.last_reply_host, sizeof actor_twin.last_reply_host, wire->host);
    actor_copy_str(actor_twin.last_reply_path, sizeof actor_twin.last_reply_path, wire->path);
    actor_copy_str(actor_twin.last_reply_type, sizeof actor_twin.last_reply_type, wire->content_type);
    actor_copy_str(actor_twin.last_reply_auth, sizeof actor_twin.last_reply_auth, wire->authorization);
    actor_copy_str(actor_twin.last_reply_body, sizeof actor_twin.last_reply_body, wire->body);
    actor_twin.last_reply_body_len = actor_u32_of_size(wire->body.len);
}
static https_outcome actor_twin_exchange_reviews(const https_exchange *exchange, https_reply *reply) {
    uint32_t idx;
    actor_twin_script fallback = {.outcome = HTTPS_ANSWERED, .status = 200, .exchanged = 1,
                                  .body = "{\"comment\":\"ok\"}"};
    if (strcmp(actor_twin.last_method, "GET") == 0) {
        fallback.body = actor_twin.review_poll_body != NULL ? actor_twin.review_poll_body : "{\"reviews\":[]}";
        actor_twin.review_poll_calls += 1U;
        return actor_reply_script(exchange, reply, &fallback);
    }
    actor_twin_record_reply(exchange->wire);
    idx = actor_twin.reply_calls;
    actor_twin.reply_calls += 1U;
    if (idx < actor_twin.reply_script_count) return actor_reply_script(exchange, reply, &actor_twin.reply_scripts[idx]);
    return actor_reply_script(exchange, reply, &fallback);
}
static https_outcome actor_twin_exchange_telegram(const https_exchange *exchange, https_reply *reply) {
    uint32_t idx = actor_twin.send_calls;
    actor_twin_script fallback = {.outcome = HTTPS_ANSWERED, .status = 200, .exchanged = 1,
                                  .body = "{\"ok\":true,\"result\":{\"message_id\":7001}}"};
    actor_twin.send_calls += 1U;
    actor_copy_str(actor_twin.last_body, sizeof actor_twin.last_body, exchange->wire->body);
    actor_twin.last_body_len = actor_u32_of_size(exchange->wire->body.len);
    if (idx < actor_twin.send_script_count) return actor_reply_script(exchange, reply, &actor_twin.send_scripts[idx]);
    return actor_reply_script(exchange, reply, &fallback);
}
static https_outcome actor_twin_exchange(void *context, const https_exchange *exchange, https_reply *reply) {
    actor_twin_script fallback = {.outcome = HTTPS_ANSWERED, .status = 200, .exchanged = 1,
                                  .body = "{\"ok\":true,\"result\":[]}"};
    (void)context;
    actor_twin_record_wire(exchange->wire);
    if (strstr(actor_twin.last_path, "getUpdates") != NULL) {
        fallback.body = actor_twin.poll_body != NULL ? actor_twin.poll_body : fallback.body;
        actor_twin.poll_calls += 1U;
        return actor_reply_script(exchange, reply, &fallback);
    }
    if (strcmp(actor_twin.last_host, "mybusiness.googleapis.com") == 0) {
        return actor_twin_exchange_reviews(exchange, reply);
    }
    return actor_twin_exchange_telegram(exchange, reply);
}
static void actor_sink_say(void *context, bool error, core_str_t line) {
    (void)context;
    (void)error;
    (void)line;
}
static bool actor_open_drivers(void) {
    blobs_config blob_cfg = {.host = &actor_host, .files = simfs_port(&actor_blob_fs),
                             .kinds = actor_blob_kinds, .windows = &actor_windows, .kind_count = 1};
    https_config http_cfg = {.host = &actor_host, .transport = {.exchange = actor_twin_exchange},
                             .sink = {.say = actor_sink_say}, .secrets = &actor_secrets, .blobs = &actor_blobs,
                             .mono = simclock_port(&actor_clock), .wall = simclock_wall_port(&actor_clock),
                             .kinds = actor_https_kinds, .kind_count = 1};
    return blobs_init(&actor_blobs, &blob_cfg) && https_init(&actor_https, &http_cfg);
}
static bool actor_open_drivers_and_host(void) {
    evhost_config host_cfg = {.application = &actor_wire.application, .files = simfs_port(&actor_event_fs),
                              .file_name = core_str_from_cstr("events"), .lock = {.ops = &actor_lock_ops},
                              .lock_key = core_str_from_cstr("events.lock"), .wall = simclock_wall_port(&actor_clock),
                              .random = {.ops = &actor_rand_ops}, .outlet = {.deliver = actor_outlet_deliver},
                              .guard = &actor_guard,
                              .tables = {actor_room.kinds, ACTOR_KINDS_CAP, actor_room.refs,
                                         ACTOR_REFS_CAP, actor_room.instances, ACTOR_INST_CAP},
                              .memory = {actor_room.memory, sizeof actor_room.memory},
                              .scratch = actor_room.scratch, .scratch_bytes = sizeof actor_room.scratch,
                              .group_bytes = INBOX_STEP_BYTES, .window_bytes = 4 * 1024 * 1024,
                              .block_bytes = 512, .group_steps = 8, .refusal_limit = 64,
                              .check_states = false};
    memset(&actor_wire, 0, sizeof actor_wire);
    inbox_bench_wire_front(&actor_wire);
    host_cfg.reserve_bytes = evhost_drain_bytes(&host_cfg);
    if (!actor_open_drivers()) return false;
    evhost_set_blobs(&actor_host, actor_blob_lookup, NULL);
    return evhost_open(&actor_host, &host_cfg, NULL) == EVHOST_OK;
}
static bool actor_pump_fwd_one(void) {
    actor_fwd_item item;
    evhost_input inp;
    if (actor_fwd_head == actor_fwd_tail) return false;
    item = actor_fwd_queue[actor_fwd_head];
    if (actor_twin.pause_send_wanted && item.kind == SOURCES_SEND_WANTED) return false;
    actor_fwd_head = (actor_fwd_head + 1U) % ACTOR_FWD_CAP;
    inp = (evhost_input){.system = 0, .kind = item.kind, .len = item.len, .payload = item.bytes};
    return evhost_push(&actor_host, &inp) == EVHOST_OK;
}
static bool actor_pump_driver(drv *http_port, drv *blob_port) {
    drv_turn turn = {.starts = evhost_starts(&actor_host), .accept = true};
    if (actor_pump_req_one() || actor_pump_fwd_one()) return true;
    if (blob_port->busy(blob_port->self)) {
        blob_port->turn(blob_port->self, &turn);
        return true;
    }
    if (!actor_twin.pause_send && http_port->busy(http_port->self)) {
        http_port->turn(http_port->self, &turn);
        return true;
    }
    return false;
}
bool actor_bench_flush_all(void) {
    drv http_port = https_driver(&actor_https);
    drv blob_port = blobs_driver(&actor_blobs);
    for (uint32_t round = 0U; round < 96U; round++) {
        evhost_rc rc_host = evhost_run(&actor_host, NULL);
        if (rc_host != EVHOST_OK && rc_host != EVHOST_IDLE) return false;
        if (rc_host == EVHOST_IDLE && !actor_pump_driver(&http_port, &blob_port)) return true;
    }
    return false;
}
actor_twin_state *actor_bench_twin(void) { return &actor_twin; }
static const char actor_creds_file[] = "TELEGRAM_BOT_TOKEN=000000:FAKE_ACTOR_BOT_TOKEN_001\n"
    "TELEGRAM_BOT_TOKEN_HOSTS=api.telegram.org\nGMB_ACCOUNT_ID=100001\n"
    "GMB_ACCOUNT_ID_HOSTS=mybusiness.googleapis.com\nGMB_LOCATION_ID=200002\n"
    "GMB_LOCATION_ID_HOSTS=mybusiness.googleapis.com\nGMB_CLIENT_ID=FAKE_REVIEWS_CLIENT_ID\n"
    "GMB_CLIENT_ID_HOSTS=oauth2.googleapis.com\nGMB_CLIENT_SECRET=FAKE_REVIEWS_CLIENT_SECRET\n"
    "GMB_CLIENT_SECRET_HOSTS=oauth2.googleapis.com\nGMB_REFRESH_TOKEN=FAKE_REVIEWS_REFRESH_TOKEN\n"
    "GMB_REFRESH_TOKEN_HOSTS=oauth2.googleapis.com\n"
    "GMB_TAKEN_HOSTS=oauth2.googleapis.com,mybusiness.googleapis.com\n";
static bool actor_load_creds(void) {
    ports_kfs_t sdir = simfs_port(&actor_secret_fs);
    core_buf_t why;
    if (!core_buf_init(&why, actor_why, sizeof actor_why)) return false;
    if (sdir.ops->replace(sdir.ctx, core_str_from_cstr("credentials"), actor_creds_file,
                          strlen(actor_creds_file), 0600) != PORTS_KFS_OK) return false;
    if (secrets_load(&actor_secrets, sdir, core_str_from_cstr("credentials"), &why) != SECRETS_OK) return false;
    return secrets_take(&actor_secrets, core_str_from_cstr("access_token"),
                        core_str_from_cstr("oauth2.googleapis.com"),
                        core_str_from_cstr("FAKE_REVIEWS_ACCESS_TOKEN_001")) == SECRETS_OK;
}
static void actor_reset_queues(void) {
    actor_fwd_head = 0U;
    actor_fwd_tail = 0U;
    actor_req_head = 0U;
    actor_req_tail = 0U;
    actor_guard.poisoned = false;
    actor_lock_held_flag = false;
}
bool actor_bench_open_fresh(void) {
    memset(&actor_room, 0, sizeof actor_room);
    memset(&actor_twin, 0, sizeof actor_twin);
    memset(&actor_host, 0, sizeof actor_host);
    actor_reset_queues();
    actor_delivery_seq = 0U;
    if (!simfs_init(&actor_event_fs, actor_event_buf, sizeof actor_event_buf,
                    ACTOR_EVENT_FILES, ACTOR_EVENT_DATA)) return false;
    if (!simfs_init(&actor_blob_fs, actor_blob_buf, sizeof actor_blob_buf,
                    ACTOR_BLOB_FILES, ACTOR_BLOB_DATA)) return false;
    if (!simfs_init(&actor_secret_fs, actor_secret_buf, sizeof actor_secret_buf,
                    ACTOR_SECRET_FILES, ACTOR_SECRET_DATA)) return false;
    simclock_init(&actor_clock, 1000U);
    simclock_wall_set(&actor_clock, ACTOR_BASE_UTC, 0U);
    return actor_load_creds() && actor_open_drivers_and_host() && actor_bench_flush_all();
}
bool actor_bench_restart_host(void) {
    memset(&actor_room, 0, sizeof actor_room);
    memset(&actor_host, 0, sizeof actor_host);
    actor_reset_queues();
    actor_twin.pause_send = false;
    actor_twin.pause_send_wanted = false;
    return actor_open_drivers_and_host() && actor_bench_flush_all();
}
bool actor_bench_push(uint16_t kind, const void *payload, uint32_t len) {
    evhost_input inp = {.system = 0, .kind = kind, .len = len, .payload = payload};
    return evhost_push(&actor_host, &inp) == EVHOST_OK && actor_bench_flush_all();
}
bool actor_bench_tick(uint32_t advance_s) {
    ports_wall_time_t wall;
    clock_tick tick;
    if (advance_s > 0U) simclock_advance(&actor_clock, (uint64_t)advance_s * 1000U);
    if (simclock_wall_now(&actor_clock, &wall) != PORTS_WALL_OK) return false;
    tick = (clock_tick){.at_s = actor_u32_of_i64(wall.sec), .asked_s = actor_u32_of_i64(wall.sec)};
    return actor_bench_push(SOURCES_CLOCK_TICK, &tick, sizeof tick) &&
           actor_bench_push(MAIL_CLOCK_TICK, &tick, sizeof tick);
}
bool actor_bench_put_blob(const char *text, uint8_t out_hash[32], uint32_t *out_len) {
    size_t len = strlen(text);
    blobs_put_request put = {.system = 0, .kind = SOURCES_IO_BLOB_STORED, .source = IO_SOURCE_PARTS,
                             .stream = actor_next_stream++, .bytes = (const unsigned char *)text, .len = len};
    if (!blobs_put(&actor_blobs, &put, out_hash)) return false;
    if (out_len != NULL) *out_len = actor_u32_of_size(len);
    return actor_bench_flush_all();
}
static bool actor_seed_recipient(const actor_seed_spec *spec, const uint8_t thread_key[32],
                                 const uint8_t mark[32]) {
    mail_recipient_blob rec = {.channel = spec->channel};
    uint16_t kind = spec->channel == 2U ? MAIL_RECIPIENT_BLOB_LONG : MAIL_RECIPIENT_BLOB;
    if (spec->chat_text == NULL) return true;
    if (spec->store_blob && !actor_bench_put_blob(spec->chat_text, rec.blob_hash, &rec.blob_bytes)) return false;
    if (!spec->store_blob) {
        if (!sha256_of(spec->chat_text, strlen(spec->chat_text), rec.blob_hash)) return false;
        rec.blob_bytes = actor_u32_of_size(strlen(spec->chat_text));
    }
    memcpy(rec.thread_key_hash, thread_key, 32);
    memcpy(rec.recipient_mark_hash, mark, 32);
    return actor_bench_push(kind, &rec, sizeof rec);
}
bool actor_bench_seed_thread(const actor_seed_spec *spec, uint8_t out_thread[16]) {
    uint8_t thread_key[32];
    uint8_t mark[32];
    mail_receive_message msg = {.text_bytes = 12, .channel = spec->channel};
    memset(thread_key, spec->tag, sizeof thread_key);
    memset(mark, (int)(spec->tag + 0x40U), sizeof mark);
    memset(msg.ext_id_hash, (int)(spec->tag + 0x10U), 32);
    memcpy(msg.thread_key_hash, thread_key, 32);
    memset(msg.text_hash, (int)(spec->tag + 0x20U), 32);
    memcpy(msg.sender_hash, mark, 32);
    if (!mail_messages_derive_thread_id(spec->channel, thread_key, out_thread)) return false;
    if (!actor_bench_push(MAIL_RECEIVE_MESSAGE, &msg, sizeof msg)) return false;
    return actor_seed_recipient(spec, thread_key, mark);
}
bool actor_bench_draft(const actor_draft_spec *spec, uint8_t out_reply[16], uint8_t out_hash[32]) {
    uint32_t len = 0U;
    mail_reply_draft req = {.author_kind = spec->author_kind, .person = spec->author_kind == 1U ? 1U : 0U};
    if (!actor_bench_put_blob(spec->text, out_hash, &len)) return false;
    memcpy(req.thread_id, spec->thread_id, 16);
    memcpy(req.text_hash, out_hash, 32);
    memset(req.nonce, spec->nonce_tag, 16);
    req.text_bytes = len;
    if (!mail_replies_derive_id(spec->thread_id, req.nonce, out_reply)) return false;
    return actor_bench_push(MAIL_REPLY_DRAFT, &req, sizeof req);
}
bool actor_bench_approve(const uint8_t reply_id[16], const uint8_t text_hash[32]) {
    mail_reply_approve req = {.revision = 1, .person = 1};
    memcpy(req.reply_id, reply_id, 16);
    memcpy(req.expected_hash, text_hash, 32);
    return actor_bench_push(MAIL_REPLY_APPROVE, &req, sizeof req);
}
const mail_replies_book *actor_bench_replies_state(void) {
    uint16_t sel = evhost_selector(&actor_host, 0, "mail.replies");
    return evhost_state(&actor_host, 0, sel, NULL);
}
const mail_messages_book *actor_bench_messages_state(void) {
    uint16_t sel = evhost_selector(&actor_host, 0, "mail.messages");
    return evhost_state(&actor_host, 0, sel, NULL);
}
bool actor_bench_log_lacks(const char *needle) {
    ports_kfs_t files = simfs_port(&actor_event_fs);
    size_t got = 0U;
    size_t need = strlen(needle);
    if (files.ops->read_all(files.ctx, core_str_from_cstr("events"), actor_raw_scan,
                            sizeof actor_raw_scan, &got) != PORTS_KFS_OK) {
        return false;
    }
    if (need == 0U || need > got) return true;
    for (size_t off = 0U; off <= got - need; off++) {
        if (memcmp(actor_raw_scan + off, needle, need) == 0) return false;
    }
    return true;
}
