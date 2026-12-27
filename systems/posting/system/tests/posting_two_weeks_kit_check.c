#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/tests/posting_two_weeks_kit.h"

#include <stdio.h>
#include <string.h>

#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/rawfile/rawfile.h"

enum { TWO_WEEKS_DRV_NO_SECRET = 6 };

static const char TWO_WEEKS_PAUSE_BODY[] =
    "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests: retry after 2400\",\"parameters\":{\"retry_after\":2400}}";

typedef struct two_weeks_reply_spec {
    uint64_t go_seq;
    uint16_t status;
    uint8_t outcome;
    uint8_t reserved[5];
    const char *body;
} two_weeks_reply_spec;

static char two_weeks_ans_buf[512];
static char two_weeks_body_buf[TWO_WEEKS_STAFF_TEXT_MAX];
static char two_weeks_line_buf[TWO_WEEKS_TEXT_MAX];
static char two_weeks_saved_wait[TWO_WEEKS_REPLY_MAX];
static char two_weeks_saved_alert[TWO_WEEKS_REPLY_MAX];
static char two_weeks_saved_show[TWO_WEEKS_REPLY_MAX];
static two_weeks_selector_hash two_weeks_after_hashes[TWO_WEEKS_SELECTORS_MAX];
static two_weeks_call_rec two_weeks_meta;

static void two_weeks_parse_json_str(const char *body, const char *key, char *out, uint32_t cap) {
    const char *found = strstr(body, key);
    const char *end;
    out[0] = '\0';
    if (found == NULL) return;
    found += strlen(key);
    end = strchr(found, '"');
    if (end != NULL) two_weeks_copy_text(out, cap, (core_str_t){found, (size_t)(end - found)});
}

static bool two_weeks_bytes_has(core_str_t hay, const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0u || nlen > hay.len) return false;
    for (size_t idx = 0u; idx + nlen <= hay.len; idx++) {
        if (memcmp(hay.ptr + idx, needle, nlen) == 0) return true;
    }
    return false;
}

static void two_weeks_copy_body(const char *src, uint32_t len) {
    uint32_t out = 0u;
    for (uint32_t idx = 0u; idx < len && out + 1u < sizeof two_weeks_body_buf; idx++) {
        two_weeks_body_buf[out] = src[idx];
        if (src[idx] == '\0') two_weeks_body_buf[out] = ' ';
        out += 1u;
    }
    two_weeks_body_buf[out] = '\0';
}

static void two_weeks_parse_path(core_str_t path, char *key_out, char *method_out) {
    const char *slash = path.ptr + path.len;
    key_out[0] = '\0';
    if (two_weeks_bytes_has(path, TWO_WEEKS_STAFF_KEY)) two_weeks_copy_text(key_out, TWO_WEEKS_KEY_MAX, core_str_from_cstr(TWO_WEEKS_STAFF_KEY));
    else if (two_weeks_bytes_has(path, TWO_WEEKS_TEST_KEY)) two_weeks_copy_text(key_out, TWO_WEEKS_KEY_MAX, core_str_from_cstr(TWO_WEEKS_TEST_KEY));
    else if (two_weeks_bytes_has(path, TWO_WEEKS_LIVE_KEY)) two_weeks_copy_text(key_out, TWO_WEEKS_KEY_MAX, core_str_from_cstr(TWO_WEEKS_LIVE_KEY));
    while (slash > path.ptr && slash[-1] != '/') slash -= 1;
    two_weeks_copy_text(method_out, TWO_WEEKS_METHOD_MAX, (core_str_t){slash, (size_t)((path.ptr + path.len) - slash)});
}

static bool two_weeks_is_of_number(char symbol) {
    const unsigned char code = (unsigned char)symbol;
    return (code >= '0' && code <= '9') || code == '-';
}

static void two_weeks_parse_chat(const char *body, char out[TWO_WEEKS_CHAT_MAX]) {
    const char *found = strstr(body, "\"chat_id\":");
    uint32_t off = 10u;
    uint32_t pos = 0u;
    if (found == NULL) return;
    if (found[off] == '"') off += 1u;
    while (two_weeks_is_of_number(found[off + pos]) && pos + 1u < TWO_WEEKS_CHAT_MAX) {
        out[pos] = found[off + pos];
        pos += 1u;
    }
    out[pos] = '\0';
}

static bool two_weeks_key_missing(const char *key_name) {
    const two_weeks_world *ctx = two_weeks_state();
    if (strcmp(key_name, TWO_WEEKS_TEST_KEY) == 0) return ctx->has_test_key == 0u;
    if (strcmp(key_name, TWO_WEEKS_LIVE_KEY) == 0) return ctx->has_live_key == 0u;
    return true;
}

static void two_weeks_answer_go(ctest_t *test, const two_weeks_reply_spec *spec) {
    uint32_t wire_cap = 0u;
    unsigned char *wire = two_weeks_wire_buf(&wire_cap);
    uint32_t body_len = spec->body != NULL ? posting_kit_u32(strlen(spec->body)) : 0u;
    outcall_answered ans = {.go_seq = spec->go_seq, .status = spec->status, .outcome = spec->outcome,
                            .exchanged = spec->status != 0u ? 1u : 0u, .body_bytes = body_len};
    posting_kit_true(test, sizeof ans + body_len <= wire_cap, __LINE__);
    memcpy(wire, &ans, sizeof ans);
    if (body_len > 0u) memcpy(wire + sizeof ans, spec->body, body_len);
    posting_kit_i64(test, posting_bench_step(two_weeks_state()->bench, CHANNELS_OUTCALL_ANSWERED, wire, posting_kit_u32(sizeof ans) + body_len),
                    EVSTEP_DONE, __LINE__);
}

static void two_weeks_reply_ok_msg(ctest_t *test, uint64_t go_seq, const char *chat, const char *kind) {
    two_weeks_reply_spec spec = {.go_seq = go_seq, .status = 200u, .body = two_weeks_ans_buf};
    (void)snprintf(two_weeks_ans_buf, sizeof two_weeks_ans_buf, "{\"ok\":true,\"result\":{\"message_id\":%u,\"chat\":{\"id\":%s,\"type\":\"%s\"}}}",
                   two_weeks_state()->next_msg_id, chat, kind);
    two_weeks_state()->next_msg_id++;
    two_weeks_answer_go(test, &spec);
}

static void two_weeks_check_staff_once(ctest_t *test, const two_weeks_staff_rec *rec) {
    two_weeks_world *ctx = two_weeks_state();
    const char *cursor = strstr(rec->text, "post ");
    const char *end;
    if (ctx->check_alerts_once == 0u || rec->is_first != 0u || cursor == NULL) return;
    end = strchr(cursor, '\n');
    two_weeks_copy_text(two_weeks_line_buf, sizeof two_weeks_line_buf, (core_str_t){cursor, end != NULL ? (size_t)(end - cursor) : strlen(cursor)});
    for (uint32_t idx = 0u; idx < ctx->told_count; idx++) posting_kit_true(test, strcmp(ctx->told_lines[idx], two_weeks_line_buf) != 0, __LINE__);
    if (ctx->told_count < TWO_WEEKS_TELLINGS_MAX) {
        two_weeks_copy_text(ctx->told_lines[ctx->told_count], TWO_WEEKS_TEXT_MAX, core_str_from_cstr(two_weeks_line_buf));
        ctx->told_count++;
    }
}

static bool two_weeks_was_delivered(const two_weeks_call_rec *rec) {
    const two_weeks_world *ctx = two_weeks_state();
    if (two_weeks_key_missing(rec->key_name) || ctx->answer_mode == TWO_WEEKS_ANSWER_NO_KEY) return false;
    return !(ctx->answer_mode == TWO_WEEKS_ANSWER_PAUSE_40 && ctx->paused_once == 0u);
}

static bool two_weeks_approved_matches(const two_weeks_approved_rec *app, const two_weeks_call_rec *rec) {
    if (strcmp(app->chat, rec->chat) != 0 || strcmp(app->key_name, rec->key_name) != 0) return false;
    return strcmp(app->text, rec->text) == 0;
}

static void two_weeks_mark_sent(ctest_t *test, two_weeks_approved_rec *app, const two_weeks_call_rec *rec, bool delivered) {
    if (rec->is_send == 0u) return;
    if (app->used != 0u && two_weeks_state()->allow_resend == 0u) posting_kit_true(test, app->used == 0u, __LINE__);
    if (delivered) app->used = 1u;
}

static void two_weeks_check_approved(ctest_t *test, const two_weeks_call_rec *rec) {
    two_weeks_world *ctx = two_weeks_state();
    bool delivered = two_weeks_was_delivered(rec);
    bool found = false;
    if (strcmp(rec->method, "deleteMessage") == 0) return;
    for (uint32_t idx = 0u; idx < ctx->approved_count; idx++) {
        two_weeks_approved_rec *app = &ctx->approved[idx];
        if (!two_weeks_approved_matches(app, rec)) continue;
        two_weeks_mark_sent(test, app, rec, delivered);
        found = true;
        break;
    }
    posting_kit_true(test, found, __LINE__);
}

static void two_weeks_respond_channel(ctest_t *test, two_weeks_call_rec *rec) {
    two_weeks_world *ctx = two_weeks_state();
    two_weeks_reply_spec no_key = {.go_seq = rec->go_seq, .outcome = TWO_WEEKS_DRV_NO_SECRET, .body = ""};
    two_weeks_reply_spec paused = {.go_seq = rec->go_seq, .status = 429u, .body = TWO_WEEKS_PAUSE_BODY};
    two_weeks_reply_spec deleted = {.go_seq = rec->go_seq, .status = 200u, .body = "{\"ok\":true,\"result\":true}"};
    if (ctx->answer_mode == TWO_WEEKS_ANSWER_HOLD) return;
    if (two_weeks_key_missing(rec->key_name) || ctx->answer_mode == TWO_WEEKS_ANSWER_NO_KEY) {
        two_weeks_answer_go(test, &no_key);
        return;
    }
    if (ctx->answer_mode == TWO_WEEKS_ANSWER_LOST) return;
    if (ctx->answer_mode == TWO_WEEKS_ANSWER_PAUSE_40 && ctx->paused_once == 0u) {
        ctx->paused_once = 1u;
        two_weeks_answer_go(test, &paused);
        return;
    }
    if (strcmp(rec->method, "deleteMessage") == 0) two_weeks_answer_go(test, &deleted);
    else two_weeks_reply_ok_msg(test, rec->go_seq, rec->chat, "channel");
}

static void two_weeks_handle_staff(ctest_t *test, const two_weeks_call_rec *meta) {
    two_weeks_world *ctx = two_weeks_state();
    two_weeks_reply_spec no_key = {.go_seq = meta->go_seq, .outcome = TWO_WEEKS_DRV_NO_SECRET, .body = ""};
    two_weeks_staff_rec *srec;
    if (ctx->staff_count >= TWO_WEEKS_STAFF_MAX) return;
    srec = &ctx->staff_calls[ctx->staff_count];
    ctx->staff_count++;
    srec->go_seq = meta->go_seq;
    srec->utc = meta->utc;
    srec->is_first = strstr(two_weeks_body_buf, "Simple will write here") != NULL ? 1u : 0u;
    two_weeks_copy_text(srec->chat, sizeof srec->chat, core_str_from_cstr(meta->chat));
    two_weeks_copy_text(srec->key_name, sizeof srec->key_name, core_str_from_cstr(TWO_WEEKS_STAFF_KEY));
    two_weeks_parse_json_str(two_weeks_body_buf, "\"text\":\"", srec->text, sizeof srec->text);
    two_weeks_check_staff_once(test, srec);
    if (ctx->staff_answer_mode == TWO_WEEKS_ANSWER_LOST) return;
    if (ctx->has_staff_key == 0u) two_weeks_answer_go(test, &no_key);
    else two_weeks_reply_ok_msg(test, srec->go_seq, TWO_WEEKS_STAFF_CHAT, "supergroup");
}

static bool two_weeks_read_request(const rawfile_record *raw, two_weeks_call_rec *meta) {
    outcall_request fixed;
    uint32_t path_off;
    uint32_t body_off;
    if (raw->head.len < sizeof fixed) return false;
    memcpy(&fixed, raw->payload, sizeof fixed);
    path_off = posting_kit_u32(sizeof fixed) + fixed.method_bytes + fixed.host_bytes;
    body_off = path_off + fixed.path_bytes + fixed.type_bytes;
    if (body_off + fixed.body_bytes > raw->head.len) return false;
    memset(meta, 0, sizeof *meta);
    meta->go_seq = fixed.go_seq;
    meta->utc = raw->head.time_us / 1000000;
    two_weeks_parse_path((core_str_t){(const char *)raw->payload + path_off, fixed.path_bytes}, meta->key_name, meta->method);
    two_weeks_copy_body((const char *)raw->payload + body_off, fixed.body_bytes);
    two_weeks_parse_chat(two_weeks_body_buf, meta->chat);
    return true;
}

static void two_weeks_note_call(ctest_t *test, const two_weeks_call_rec *meta) {
    two_weeks_world *ctx = two_weeks_state();
    two_weeks_call_rec *crec;
    const char *field;
    posting_kit_true(test, ctx->call_count < TWO_WEEKS_CALLS_MAX, __LINE__);
    if (ctx->call_count >= TWO_WEEKS_CALLS_MAX) return;
    crec = &ctx->calls[ctx->call_count];
    ctx->call_count++;
    *crec = *meta;
    crec->is_send = strcmp(crec->method, "sendPhoto") == 0 || strcmp(crec->method, "sendMessage") == 0 ? 1u : 0u;
    field = crec->is_send != 0u || strcmp(crec->method, "editMessageCaption") == 0 ? "\"caption\":\"" : "\"text\":\"";
    two_weeks_parse_json_str(two_weeks_body_buf, field, crec->text, sizeof crec->text);
    two_weeks_check_approved(test, crec);
    two_weeks_respond_channel(test, crec);
}

void two_weeks_handle_outcall(ctest_t *test, const void *raw_rec) {
    const rawfile_record *raw = raw_rec;
    if (!two_weeks_read_request(raw, &two_weeks_meta)) {
        posting_kit_true(test, false, __LINE__);
        return;
    }
    if (strcmp(two_weeks_meta.key_name, TWO_WEEKS_STAFF_KEY) == 0) {
        two_weeks_handle_staff(test, &two_weeks_meta);
        return;
    }
    two_weeks_note_call(test, &two_weeks_meta);
}

void two_weeks_accept_declare(ctest_t *test, const void *raw_rec) {
    const rawfile_record *raw = raw_rec;
    declare_row row;
    endpoints_verdict verdict;
    if (raw->head.len < sizeof row) return;
    memcpy(&row, raw->payload, sizeof row);
    memset(&verdict, 0, sizeof verdict);
    verdict.address = row.address;
    verdict.row_kind = row.row_kind;
    verdict.verdict = ENDPOINTS_ACCEPTED;
    verdict.row = row.row;
    memcpy(verdict.hash, row.hash, ENDPOINTS_HASH_BYTES);
    posting_kit_i64(test, posting_bench_routed(two_weeks_state()->bench, POSTING_FOREIGN_ENDPOINTS_VERDICT, &verdict, sizeof verdict), EVSTEP_DONE, __LINE__);
}

static bool two_weeks_is_urgent(uint16_t kind) {
    return kind == EDITORIAL_PUB_DUE || kind == EDITORIAL_NOTICE_WANTED || kind == CHANNELS_OUTCALL_WANT ||
           kind == CHANNELS_OUTCALL_GO || kind == CHANNELS_OUTCALL_REQUEST || kind == CHANNELS_OUTCALL_ANSWERED;
}

void two_weeks_check_invariants(ctest_t *test) {
    two_weeks_world *ctx = two_weeks_state();
    const evstep_area *area = &ctx->bench->area;
    rawfile_record raw;
    ctx->check_count += 1u;
    while (ctx->scan_offset < area->used &&
           rawfile_parse(area->bytes + ctx->scan_offset, area->used - ctx->scan_offset, ctx->scan_offset, &raw)) {
        ctx->scan_offset += raw.size;
        if (two_weeks_is_urgent(raw.head.kind)) ctx->urgent_seen = 1u;
        if (raw.head.kind == CHANNELS_OUTCALL_REQUEST) two_weeks_handle_outcall(test, &raw);
        else if (raw.head.kind == EDITORIAL_DECLARE_ROW || raw.head.kind == CHANNELS_DECLARE_ROW || raw.head.kind == ASSIST_DECLARE_ROW) {
            two_weeks_accept_declare(test, &raw);
        }
    }
}

void two_weeks_expect_calls(ctest_t *test, const two_weeks_expected_call *list, uint32_t count) {
    const two_weeks_world *ctx = two_weeks_state();
    posting_kit_u64(test, ctx->call_count, count, __LINE__);
    for (uint32_t idx = 0u; idx < count && idx < ctx->call_count; idx++) {
        posting_kit_i64(test, ctx->calls[idx].utc / 60, list[idx].utc / 60, __LINE__);
        posting_kit_text(test, ctx->calls[idx].method, list[idx].method, __LINE__);
        posting_kit_text(test, ctx->calls[idx].chat, list[idx].chat, __LINE__);
        posting_kit_text(test, ctx->calls[idx].key_name, list[idx].key_name, __LINE__);
        posting_kit_text(test, ctx->calls[idx].text, list[idx].text, __LINE__);
    }
}

static void two_weeks_hash_module(ctest_t *test, const ev_module *mod, two_weeks_selector_hash *out, uint32_t *count) {
    posting_bench *bench = two_weeks_state()->bench;
    for (uint16_t sel = 0u; sel < mod->selector_count && *count < TWO_WEEKS_SELECTORS_MAX; sel++) {
        uint32_t bytes = 0u;
        uint16_t idx = evplan_selector_named(&bench->plan, 0u, mod->selectors[sel].name);
        const void *ptr = evplan_state(&bench->plan, 0u, idx, &bytes);
        out[*count].bytes = bytes;
        posting_kit_true(test, sha256_of(ptr, bytes, out[*count].digest), __LINE__);
        *count += 1u;
    }
}

static void two_weeks_hash_states(ctest_t *test, two_weeks_selector_hash *out, uint32_t *count_out) {
    const ev_system *sys = two_weeks_state()->bench->systems[0];
    uint32_t count = 0u;
    for (uint16_t sub = 0u; sub < sys->subsystem_count; sub++) {
        const ev_subsystem *subsys = &sys->subsystems[sub];
        for (uint16_t inst = 0u; inst < subsys->instance_count; inst++) two_weeks_hash_module(test, subsys->instances[inst].module, out, &count);
    }
    *count_out = count;
}

static void two_weeks_refold(ctest_t *test) {
    posting_bench *bench = two_weeks_state()->bench;
    uint32_t offset = 0u;
    rawfile_record raw;
    evplan_clear_states(&bench->plan, 0u);
    while (offset < bench->area.used) {
        ev_head head;
        posting_kit_true(test, rawfile_parse(bench->area.bytes + offset, bench->area.used - offset, offset, &raw), __LINE__);
        head = evstep_head_of(&raw);
        evstep_fold(&bench->plan, 0u, &head, raw.payload);
        offset += raw.size;
    }
}

void two_weeks_check_replay(ctest_t *test, const char *show_post) {
    two_weeks_world *ctx = two_weeks_state();
    uint32_t before_count = 0u;
    uint32_t after_count = 0u;
    two_weeks_morning(test, show_post);
    memcpy(two_weeks_saved_wait, ctx->waiting_reply, sizeof two_weeks_saved_wait);
    memcpy(two_weeks_saved_alert, ctx->alerts_reply, sizeof two_weeks_saved_alert);
    memcpy(two_weeks_saved_show, ctx->show_reply, sizeof two_weeks_saved_show);
    two_weeks_hash_states(test, ctx->state_hashes, &before_count);
    two_weeks_refold(test);
    two_weeks_hash_states(test, two_weeks_after_hashes, &after_count);
    posting_kit_u64(test, after_count, before_count, __LINE__);
    for (uint32_t idx = 0u; idx < before_count && idx < after_count; idx++) {
        posting_kit_true(test, memcmp(ctx->state_hashes[idx].digest, two_weeks_after_hashes[idx].digest, SHA256_BYTES) == 0, __LINE__);
    }
    two_weeks_morning(test, show_post);
    posting_kit_text(test, ctx->waiting_reply, two_weeks_saved_wait, __LINE__);
    posting_kit_text(test, ctx->alerts_reply, two_weeks_saved_alert, __LINE__);
    if (show_post != NULL && show_post[0] != '\0') posting_kit_text(test, ctx->show_reply, two_weeks_saved_show, __LINE__);
}

bool two_weeks_find_pub_in_alerts(char out_pub[TWO_WEEKS_HEX_MAX]) {
    return two_weeks_extract_field(two_weeks_state()->alerts_reply, "pub_id=", out_pub, 32u);
}

uint32_t two_weeks_count_calls_to(const char *chat) {
    const two_weeks_world *ctx = two_weeks_state();
    uint32_t found = 0u;
    for (uint32_t idx = 0u; idx < ctx->call_count; idx++) if (strcmp(ctx->calls[idx].chat, chat) == 0) found += 1u;
    return found;
}

uint32_t two_weeks_count_staff_with(const char *needle) {
    const two_weeks_world *ctx = two_weeks_state();
    uint32_t found = 0u;
    for (uint32_t idx = 0u; idx < ctx->staff_count; idx++) if (strstr(ctx->staff_calls[idx].text, needle) != NULL) found += 1u;
    return found;
}
