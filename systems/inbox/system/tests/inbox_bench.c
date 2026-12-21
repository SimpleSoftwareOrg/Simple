#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "systems/inbox/system/inbox_system.h"
#include "systems/inbox/system/tests/inbox_bench.h"

static _Alignas(8) unsigned char inbox_bench_area[INBOX_BENCH_AREA_BYTES];
static _Alignas(8) unsigned char inbox_bench_scratch[INBOX_BENCH_SCRATCH_BYTES];
static _Alignas(8) unsigned char inbox_bench_answer_buf[OUTCALL_ANSWERED_BYTES + OUTCALL_ANSWERED_TAIL_MAX];
static _Alignas(8) unsigned char inbox_bench_hook_cfg_buf[INBOX_BENCH_HOOK_CFG_MAX];

static const unsigned char *bench_blob_lookup(void *context, const unsigned char *hash, uint32_t *bytes) {
    inbox_bench *bench = context;
    uint32_t limit = bench->blob_count <= INBOX_BENCH_BLOBS_MAX ? bench->blob_count : (uint32_t)INBOX_BENCH_BLOBS_MAX;
    for (uint32_t index = 0; index < limit; index++) {
        if (bench->blobs[index].used == 0) continue;
        if (memcmp(bench->blobs[index].hash, hash, OUTCALL_HASH_BYTES) != 0) continue;
        if (bytes != NULL) *bytes = bench->blobs[index].len;
        return bench->blobs[index].bytes;
    }
    return NULL;
}

static bool bench_store_blob(inbox_bench *bench, const char *body, uint32_t body_len,
                             uint8_t out_hash[OUTCALL_HASH_BYTES]) {
    inbox_bench_blob *slot;
    if (body_len > INBOX_BENCH_BLOB_BYTES_MAX || bench->blob_count >= INBOX_BENCH_BLOBS_MAX) return false;
    if (!sha256_of(body, body_len, out_hash)) return false;
    for (uint32_t index = 0; index < bench->blob_count; index++)
        if (memcmp(bench->blobs[index].hash, out_hash, OUTCALL_HASH_BYTES) == 0) return true;
    slot = &bench->blobs[bench->blob_count];
    memset(slot, 0, sizeof *slot);
    memcpy(slot->hash, out_hash, OUTCALL_HASH_BYTES);
    if (body_len > 0) memcpy(slot->bytes, body, body_len);
    slot->len = body_len;
    slot->used = 1;
    bench->blob_count += 1U;
    return true;
}

static int64_t bench_wall_sec(inbox_bench *bench) {
    ports_wall_time_t wall;
    if (simclock_wall_now(&bench->clock, &wall) != PORTS_WALL_OK) return 0;
    return wall.sec;
}

static int64_t bench_wall_us(inbox_bench *bench) {
    ports_wall_time_t wall;
    if (simclock_wall_now(&bench->clock, &wall) != PORTS_WALL_OK) return INT64_MIN;
    return wall.sec * 1000000 + (int64_t)wall.ms * 1000;
}

static uint32_t bench_tick_sec(inbox_bench *bench) {
    int64_t sec = bench_wall_sec(bench);
    uint32_t out = 0;
    if (sec <= 0 || sec > UINT32_MAX) return 0U;
    memcpy(&out, &sec, sizeof out);
    return out;
}

static bool bench_size_u32(size_t value, uint32_t limit, uint32_t *out) {
    if (value > limit) return false;
    memcpy(out, &value, sizeof *out);
    return true;
}

static void bench_record_request(inbox_bench *bench, const unsigned char *payload, uint32_t len) {
    inbox_bench_req *slot;
    uint32_t fixed_len = 0;
    uint32_t tail_len;
    if (!bench_size_u32(sizeof(outcall_request), UINT32_MAX, &fixed_len)) return;
    if (len < fixed_len || bench->request_count >= INBOX_BENCH_REQUESTS_MAX) return;
    tail_len = len - fixed_len;
    if (tail_len > INBOX_BENCH_REQ_TAIL_MAX) return;
    slot = &bench->requests[bench->request_count];
    memset(slot, 0, sizeof *slot);
    memcpy(&slot->fixed, payload, sizeof slot->fixed);
    if (tail_len > 0) memcpy(slot->tail, payload + sizeof slot->fixed, tail_len);
    slot->tail_len = tail_len;
    bench->request_count += 1U;
}

static void bench_queue_forward(inbox_bench *bench, uint16_t kind, const unsigned char *payload, uint32_t len) {
    inbox_bench_forward *slot;
    uint16_t len_u16 = 0;
    if (len == 0 || len > sizeof slot->bytes || bench->pending_count >= INBOX_BENCH_FORWARD_MAX) return;
    memcpy(&len_u16, &len, sizeof len_u16);
    slot = &bench->pending_mail[bench->pending_count];
    slot->kind = kind;
    slot->len = len_u16;
    memset(slot->reserved, 0, sizeof slot->reserved);
    memcpy(slot->bytes, payload, len);
    bench->pending_count += 1U;
}

typedef struct bench_bridge_row {
    uint16_t from_kind;
    uint16_t to_kind;
    uint32_t bytes;
} bench_bridge_row;

static void bench_forward_bridge(inbox_bench *bench, const rawfile_record *rec) {
    static const bench_bridge_row rows[8] = {
        {SOURCES_MESSAGE_READY, MAIL_RECEIVE_MESSAGE, sizeof(mail_receive_message)},
        {SOURCES_MESSAGE_WINDOW, MAIL_RECEIVE_WINDOW, sizeof(mail_receive_window)},
        {SOURCES_RECIPIENT_BLOB, MAIL_RECIPIENT_BLOB, sizeof(mail_recipient_blob)},
        {SOURCES_RECIPIENT_BLOB_LONG, MAIL_RECIPIENT_BLOB_LONG, sizeof(mail_recipient_blob)},
        {MAIL_SEND_WANTED, SOURCES_SEND_WANTED, sizeof(sources_send_wanted)},
        {MAIL_SEND_WANTED_LONG, SOURCES_SEND_WANTED_LONG, sizeof(sources_send_wanted)},
        {MAIL_SEND_CANCEL, SOURCES_SEND_CANCEL, sizeof(sources_send_cancel)},
        {SOURCES_SEND_ENDED, MAIL_SEND_ENDED, sizeof(mail_send_ended)},
    };
    for (uint32_t index = 0U; index < 8U; index++) {
        if (rec->head.kind == rows[index].from_kind && rec->head.len == rows[index].bytes) {
            bench_queue_forward(bench, rows[index].to_kind, rec->payload, rec->head.len);
            return;
        }
    }
}

static void bench_collect_outputs(inbox_bench *bench, uint32_t start, uint32_t total) {
    uint32_t offset = start;
    uint32_t end = start + total;
    rawfile_record rec;
    while (offset < end && rawfile_parse(bench->area.bytes + offset, end - offset, offset, &rec)) {
        bench->total_records += 1U;
        if (offset > start && rec.head.kind == SOURCES_OUTCALL_REQUEST) {
            bench_record_request(bench, rec.payload, rec.head.len);
        }
        if (offset > start) bench_forward_bridge(bench, &rec);
        offset += rec.size;
    }
}

static evstep_rc bench_run_one(inbox_bench *bench, const inbox_bench_event *event) {
    evstep_engine engine = {.plan = &bench->plan, .scratch = inbox_bench_scratch,
                            .scratch_bytes = sizeof inbox_bench_scratch, .check_states = false,
                            .blobs = bench_blob_lookup, .blob_context = bench};
    evstep_input input = {.system = 0, .stored = false, .origin = event->origin,
                          .head = {.len = event->len, .kind = event->kind, .seq = bench->next_seq,
                                   .time_us = bench_wall_us(bench)},
                          .payload = event->payload};
    evstep_result result;
    evstep_rc status = evstep_run(&engine, &input, &bench->area, &result);
    if (status == EVSTEP_DONE || status == EVSTEP_REFUSED) {
        bench->next_seq = result.next_seq;
        bench_collect_outputs(bench, result.start, result.bytes);
    }
    return status;
}

static evstep_rc bench_flush_mail(inbox_bench *bench) {
    while (bench->pending_count > 0) {
        inbox_bench_forward item = bench->pending_mail[0];
        inbox_bench_event event = {.kind = item.kind, .payload = item.bytes, .len = item.len};
        if (bench->pending_count > 1)
            memmove(&bench->pending_mail[0], &bench->pending_mail[1], (size_t)(bench->pending_count - 1U) * sizeof bench->pending_mail[0]);
        bench->pending_count -= 1U;
        if (item.kind == MAIL_RECEIVE_MESSAGE) bench->forwarded_count += 1U;
        evstep_rc status = bench_run_one(bench, &event);
        if (status != EVSTEP_DONE) return status;
    }
    return EVSTEP_DONE;
}

bool inbox_bench_open(inbox_bench *bench, evwire_mode mode, evwire_report *report) {
    evplan_args args;
    memset(bench, 0, sizeof *bench);
    memset(inbox_bench_area, 0, sizeof inbox_bench_area);
    memset(inbox_bench_scratch, 0, sizeof inbox_bench_scratch);
    inbox_bench_wire_front(bench);
    args = (evplan_args){.application = &bench->application, .mode = mode,
                         .tables = {.kinds = bench->kinds, .kind_cap = INBOX_BENCH_KINDS,
                                    .refs = bench->refs, .ref_cap = INBOX_BENCH_REFS,
                                    .instances = bench->instances, .instance_cap = INBOX_BENCH_INSTANCES}};
    if (evplan_build(&bench->plan, &args, report) != EVPLAN_OK) return false;
    bench->area = (evstep_area){.bytes = inbox_bench_area, .used = 0, .cap = sizeof inbox_bench_area};
    simclock_init(&bench->clock, 1000u);
    simclock_wall_set(&bench->clock, INBOX_BENCH_START_UTC, 0u);
    bench->next_seq = 1u;
    return true;
}

evstep_rc inbox_bench_step_event(inbox_bench *bench, const inbox_bench_event *event) {
    evstep_rc status = bench_run_one(bench, event);
    if (status != EVSTEP_DONE) return status;
    return bench_flush_mail(bench);
}

evstep_rc inbox_bench_step(inbox_bench *bench, uint16_t kind, const void *payload, uint32_t len) {
    inbox_bench_event event = {.kind = kind, .payload = payload, .len = len};
    return inbox_bench_step_event(bench, &event);
}

bool inbox_bench_tick(inbox_bench *bench, uint32_t advance_s) {
    clock_tick tick;
    if (advance_s > 0) simclock_advance(&bench->clock, (uint64_t)advance_s * 1000u);
    tick = (clock_tick){.at_s = bench_tick_sec(bench), .asked_s = bench_tick_sec(bench)};
    if (inbox_bench_step(bench, SOURCES_CLOCK_TICK, &tick, sizeof tick) != EVSTEP_DONE) return false;
    return inbox_bench_step(bench, MAIL_CLOCK_TICK, &tick, sizeof tick) == EVSTEP_DONE;
}

bool inbox_bench_add_chat(inbox_bench *bench, int64_t chat_id) {
    sources_chat_change change = {.channel = SOURCES_CHANNEL_TELEGRAM};
    char room[32];
    core_buf_t buf;
    uint8_t blob_hash[OUTCALL_HASH_BYTES];
    uint32_t blob_len = 0U;
    uint64_t mag = chat_id < 0 ? (uint64_t)(-(chat_id + 1)) + 1U : (uint64_t)chat_id;
    if (!telegram_in_chat_hash(chat_id, change.chat_hash)) return false;
    if (!core_buf_init(&buf, room, sizeof room)) return false;
    if (chat_id < 0) core_buf_put_char(&buf, '-');
    core_buf_put_u64(&buf, mag);
    if (core_buf_overflow(&buf) || !bench_size_u32(core_buf_len(&buf), UINT32_MAX, &blob_len)) return false;
    if (!bench_store_blob(bench, room, blob_len, blob_hash)) return false;
    memset(room, 0, sizeof room);
    return inbox_bench_step(bench, SOURCES_CHAT_ADDED, &change, sizeof change) == EVSTEP_DONE;
}

bool inbox_bench_set_tg_settings(inbox_bench *bench, uint32_t period_s, uint16_t timeout_s, uint8_t limit) {
    sources_settings_set settings = {.period_s = period_s, .timeout_s = timeout_s,
                                     .limit = limit, .channel = SOURCES_CHANNEL_TELEGRAM};
    return inbox_bench_step(bench, SOURCES_SETTINGS_SET, &settings, sizeof settings) == EVSTEP_DONE;
}

bool inbox_bench_set_reviews_settings(inbox_bench *bench, uint32_t period_s, uint16_t cold_start_days) {
    sources_reviews_settings settings = {.period_s = period_s, .cold_start_days = cold_start_days,
                                         .channel = SOURCES_CHANNEL_REVIEWS};
    return inbox_bench_step(bench, SOURCES_REVIEWS_SETTINGS, &settings, sizeof settings) == EVSTEP_DONE;
}

bool inbox_bench_set_hook_settings(inbox_bench *bench, const inbox_bench_hook_cfg *cfg) {
    sources_hook_settings head = {.dm_window_s = cfg->dm_window_s, .comment_window_s = cfg->comment_window_s,
                                  .account_count = cfg->count};
    uint32_t total = 0;
    size_t raw_total = sizeof head + (size_t)cfg->count * SOURCES_HOOK_ACCOUNT_BYTES;
    if (cfg->count > SOURCES_HOOK_ACCOUNTS_MAX) return false;
    if (!bench_size_u32(raw_total, sizeof inbox_bench_hook_cfg_buf, &total)) return false;
    memset(inbox_bench_hook_cfg_buf, 0, total);
    memcpy(inbox_bench_hook_cfg_buf, &head, sizeof head);
    for (uint8_t index = 0; index < cfg->count; index++) {
        sources_hook_account row;
        memset(&row, 0, sizeof row);
        row.product = cfg->accounts[index].product;
        if (!hooks_in_account_hash(core_str_from_cstr(cfg->accounts[index].account_id), row.account_hash)) {
            return false;
        }
        memcpy(inbox_bench_hook_cfg_buf + sizeof head + (uint32_t)index * sizeof row, &row, sizeof row);
    }
    return inbox_bench_step(bench, SOURCES_HOOK_SETTINGS, inbox_bench_hook_cfg_buf, total) == EVSTEP_DONE;
}

bool inbox_bench_deliver_hook(inbox_bench *bench, const inbox_bench_hook_spec *spec) {
    sources_hook_received event;
    uint32_t body_len = 0;
    const char *text = spec->body != NULL ? spec->body : "";
    if (!bench_size_u32(strlen(text), INBOX_BENCH_BLOB_BYTES_MAX, &body_len)) return false;
    memset(&event, 0, sizeof event);
    if (spec->store_blob != 0 && !bench_store_blob(bench, text, body_len, event.blob_hash)) return false;
    if (spec->store_blob == 0 && !sha256_of(text, body_len, event.blob_hash)) return false;
    event.arrived_utc = bench_wall_sec(bench);
    event.byte_count = spec->override_bytes != 0 ? spec->claimed_bytes : body_len;
    event.product = spec->product;
    return inbox_bench_step(bench, SOURCES_HOOK_RECEIVED, &event, sizeof event) == EVSTEP_DONE;
}

bool inbox_bench_hook_seen_at(const inbox_bench *bench, uint32_t occur, sources_hook_seen *out_seen) {
    uint32_t offset = 0;
    uint32_t found = 0;
    rawfile_record rec;
    while (offset < bench->area.used && rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (rec.head.kind == SOURCES_HOOK_SEEN && rec.head.len == sizeof *out_seen && found == occur) {
            memcpy(out_seen, rec.payload, sizeof *out_seen);
            return true;
        }
        if (rec.head.kind == SOURCES_HOOK_SEEN && rec.head.len == sizeof *out_seen) found += 1U;
        offset += rec.size;
    }
    return false;
}

bool inbox_bench_set_retention(inbox_bench *bench, uint8_t channel, uint16_t open_days, uint16_t closed_days) {
    mail_retention_set settings = {.open_days = open_days, .closed_days = closed_days, .channel = channel};
    return inbox_bench_step(bench, MAIL_SET_RETENTION, &settings, sizeof settings) == EVSTEP_DONE;
}

bool inbox_bench_mark(inbox_bench *bench, uint16_t kind, const uint8_t message_id[MAIL_ID_BYTES], uint32_t person) {
    mail_mark_state req = {.person = person};
    memcpy(req.message_id, message_id, MAIL_ID_BYTES);
    return inbox_bench_step(bench, kind, &req, sizeof req) == EVSTEP_DONE;
}

bool inbox_bench_set_window(inbox_bench *bench, uint8_t channel, uint32_t window_s) {
    mail_answer_window_set req = {.window_s = window_s, .channel = channel};
    return inbox_bench_step(bench, MAIL_SET_ANSWER_WINDOW, &req, sizeof req) == EVSTEP_DONE;
}

bool inbox_bench_draft_reply(inbox_bench *bench, const mail_reply_draft *req) {
    return inbox_bench_step(bench, MAIL_REPLY_DRAFT, req, sizeof *req) == EVSTEP_DONE;
}

bool inbox_bench_edit_reply(inbox_bench *bench, const mail_reply_edit *req) {
    return inbox_bench_step(bench, MAIL_REPLY_EDIT, req, sizeof *req) == EVSTEP_DONE;
}

bool inbox_bench_approve_reply(inbox_bench *bench, const mail_reply_approve *req) {
    return inbox_bench_step(bench, MAIL_REPLY_APPROVE, req, sizeof *req) == EVSTEP_DONE;
}

bool inbox_bench_reply_sent(inbox_bench *bench, const uint8_t reply_id[MAIL_ID_BYTES],
                            const uint8_t far_id_hash[MAIL_HASH_BYTES]) {
    mail_reply_sent fact;
    memset(&fact, 0, sizeof fact);
    memcpy(fact.reply_id, reply_id, MAIL_ID_BYTES);
    memcpy(fact.far_id_hash, far_id_hash, MAIL_HASH_BYTES);
    fact.sent_utc = bench_wall_sec(bench);
    return inbox_bench_step(bench, MAIL_REPLY_SENT, &fact, sizeof fact) == EVSTEP_DONE;
}

static bool bench_last_log_record(const inbox_bench *bench, uint16_t kind, void *out, uint32_t want_len) {
    uint32_t offset = 0;
    bool found = false;
    rawfile_record rec;
    while (offset < bench->area.used && rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (rec.head.kind == kind && rec.head.len == want_len) {
            memcpy(out, rec.payload, want_len);
            found = true;
        }
        offset += rec.size;
    }
    return found;
}

bool inbox_bench_last_reply_ready(const inbox_bench *bench, mail_reply_ready *out_ready) {
    return bench_last_log_record(bench, MAIL_REPLY_READY, out_ready, sizeof *out_ready);
}

bool inbox_bench_last_reply_reject(const inbox_bench *bench, mail_reply_rejected *out_rejected) {
    return bench_last_log_record(bench, MAIL_REPLY_REJECTED, out_rejected, sizeof *out_rejected);
}

bool inbox_bench_last_hook_ended(const inbox_bench *bench, sources_hook_ended *out_ended) {
    return bench_last_log_record(bench, SOURCES_HOOK_ENDED, out_ended, sizeof *out_ended);
}

static bool bench_emit_blob_stored(inbox_bench *bench, uint64_t stream, uint32_t bytes,
                                   const uint8_t hash[OUTCALL_HASH_BYTES]) {
    io_blob_stored stored = {.stream = stream, .bytes = bytes, .system = INBOX_SYSTEM_NUMBER,
                             .source = IO_SOURCE_DRIVER, .outcome = IO_STORED_OK};
    memcpy(stored.hash, hash, OUTCALL_HASH_BYTES);
    bench->blob_stored_count += 1U;
    return inbox_bench_step(bench, SOURCES_IO_BLOB_STORED, &stored, sizeof stored) == EVSTEP_DONE;
}

static void fill_answer_scalars(const inbox_bench_answer_spec *spec, outcall_answered *head) {
    memset(head, 0, sizeof *head);
    head->go_seq = spec->go_seq;
    head->retry_after_s = spec->retry_after_s;
    head->captured = spec->captured;
    head->status = spec->status;
    head->outcome = spec->driver_outcome;
    head->in_blob = spec->in_blob;
    head->exchanged = spec->exchanged;
}

static bool prepare_answer_head(inbox_bench *bench, const inbox_bench_answer_spec *spec,
                                outcall_answered *head, uint32_t *out_tail_len) {
    uint32_t body_len = 0;
    fill_answer_scalars(spec, head);
    if (spec->body != NULL && !bench_size_u32(strlen(spec->body), INBOX_BENCH_BLOB_BYTES_MAX, &body_len)) return false;
    if (spec->in_blob != 0) {
        *out_tail_len = 0;
        if (!bench_store_blob(bench, spec->body != NULL ? spec->body : "", body_len, head->blob_hash)) return false;
        return bench_emit_blob_stored(bench, spec->go_seq, body_len, head->blob_hash);
    }
    if (body_len > OUTCALL_ANSWERED_TAIL_MAX) return false;
    head->body_bytes = body_len;
    *out_tail_len = body_len;
    return true;
}

bool inbox_bench_answer(inbox_bench *bench, const inbox_bench_answer_spec *spec) {
    outcall_answered head;
    uint32_t head_len = 0;
    uint32_t tail_len = 0;
    if (!bench_size_u32(sizeof head, UINT32_MAX, &head_len)) return false;
    if (!prepare_answer_head(bench, spec, &head, &tail_len)) return false;
    if (head_len > UINT32_MAX - tail_len) return false;
    memcpy(inbox_bench_answer_buf, &head, sizeof head);
    if (tail_len > 0 && spec->body != NULL) memcpy(inbox_bench_answer_buf + sizeof head, spec->body, tail_len);
    return inbox_bench_step(bench, SOURCES_OUTCALL_ANSWERED, inbox_bench_answer_buf,
                            head_len + tail_len) == EVSTEP_DONE;
}

bool inbox_bench_restart(inbox_bench *bench) {
    uint32_t offset = 0;
    rawfile_record rec;
    ev_started started = {.starts = 1};
    evplan_clear_states(&bench->plan, 0);
    while (offset < bench->area.used) {
        if (!rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) return false;
        evstep_fold(&bench->plan, 0, &rec.head, rec.payload);
        offset += rec.size;
    }
    if (offset != bench->area.used) return false;
    return inbox_bench_step(bench, EV_KIND_STARTED, &started, sizeof started) == EVSTEP_DONE;
}

bool inbox_bench_req_host_is(const inbox_bench_req *req, const char *host) {
    size_t host_len = strlen(host);
    size_t off = req->fixed.method_bytes;
    if (host_len != req->fixed.host_bytes || off + req->fixed.host_bytes > req->tail_len) return false;
    return memcmp(req->tail + off, host, host_len) == 0;
}

const inbox_bench_req *inbox_bench_find_host(const inbox_bench *bench, const char *host, uint32_t occur) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < bench->request_count; index++) {
        if (!inbox_bench_req_host_is(&bench->requests[index], host)) continue;
        if (seen == occur) return &bench->requests[index];
        seen += 1U;
    }
    return NULL;
}

bool inbox_bench_req_has_text(const inbox_bench_req *req, const char *needle) {
    size_t need = strlen(needle);
    if (need == 0 || need > req->tail_len) return false;
    for (uint32_t off = 0; off + need <= req->tail_len; off++) {
        if (memcmp(req->tail + off, needle, need) == 0) return true;
    }
    return false;
}

uint32_t inbox_bench_count_log_kind(const inbox_bench *bench, uint16_t kind) {
    uint32_t offset = 0;
    uint32_t found = 0;
    rawfile_record rec;
    while (offset < bench->area.used && rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (rec.head.kind == kind) found += 1U;
        offset += rec.size;
    }
    return found;
}

static bool bytes_contain(const unsigned char *haystack, uint32_t hay_len, const char *needle, size_t need) {
    if (need == 0 || need > hay_len) return false;
    for (uint32_t off = 0; off + need <= hay_len; off++) {
        if (memcmp(haystack + off, needle, need) == 0) return true;
    }
    return false;
}

bool inbox_bench_log_lacks(const inbox_bench *bench, const char *forbidden) {
    uint32_t offset = 0;
    size_t need = strlen(forbidden);
    rawfile_record rec;
    while (offset < bench->area.used && rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &rec)) {
        if (bytes_contain(rec.payload, rec.head.len, forbidden, need)) return false;
        offset += rec.size;
    }
    return true;
}

const mail_messages_book *inbox_bench_mail(const inbox_bench *bench) {
    uint32_t bytes = 0;
    return evplan_state(&bench->plan, 0, evplan_selector_named(&bench->plan, 0, "mail.messages"), &bytes);
}

const mail_replies_book *inbox_bench_replies(const inbox_bench *bench) {
    uint32_t bytes = 0;
    return evplan_state(&bench->plan, 0, evplan_selector_named(&bench->plan, 0, "mail.replies"), &bytes);
}

const telegram_in_poll *inbox_bench_telegram(const inbox_bench *bench) {
    uint32_t bytes = 0;
    return evplan_state(&bench->plan, 0, evplan_selector_named(&bench->plan, 0, "sources.telegram_in"), &bytes);
}

const reviews_in_poll *inbox_bench_reviews(const inbox_bench *bench) {
    uint32_t bytes = 0;
    return evplan_state(&bench->plan, 0, evplan_selector_named(&bench->plan, 0, "sources.reviews_in"), &bytes);
}

const hooks_in_book *inbox_bench_hooks(const inbox_bench *bench) {
    uint32_t bytes = 0;
    return evplan_state(&bench->plan, 0, evplan_selector_named(&bench->plan, 0, "sources.hooks_in"), &bytes);
}

const outcall_calls *inbox_bench_outcall(const inbox_bench *bench) {
    uint32_t bytes = 0;
    return evplan_state(&bench->plan, 0, evplan_selector_named(&bench->plan, 0, "outcall.calls"), &bytes);
}

const outcall_blobs *inbox_bench_outcall_blobs(const inbox_bench *bench) {
    uint32_t bytes = 0;
    return evplan_state(&bench->plan, 0, evplan_selector_named(&bench->plan, 0, "outcall.blobs"), &bytes);
}
