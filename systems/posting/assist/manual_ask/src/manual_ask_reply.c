#include <string.h>

#include "lib/fmt/jw/jw.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/assist/manual_ask/src/manual_ask_internal.h"

typedef struct manual_ask_answer {
    core_str_t line;
    core_str_t post;
} manual_ask_answer;

static const char MANUAL_ASK_WITHDRAWN[] = "this text was withdrawn, do not post it now; was it posted already? call manual_posted if it was posted,"
                                           " else manual_skip";

static void manual_ask_fill_text_line(rows *builder, const void *subject) {
    const manual_ask_answer *answer = subject;
    rows_begin(builder, 1u);
    rows_text(builder, 1u, answer->line);
    if (answer->post.len == 0u) return;
    rows_begin(builder, 2u);
    rows_literal(builder, "\ntext:\n");
    rows_text(builder, 2u, answer->post);
}

static void manual_ask_send_rows(ev_out *out, uint64_t conn, const manual_ask_answer *answer, uint8_t is_error) {
    rows_reply reply = {.fill = manual_ask_fill_text_line, .subject = answer, .is_error = is_error};
    call_reply fixed = {0};
    uint32_t bytes = rows_prepare(&reply, conn, &fixed);
    unsigned char *tail = manual_ask_emit_call_reply(out, &fixed, bytes);
    if (tail == NULL) return;
    if (bytes > 0u) rows_fill(&reply, tail, bytes);
    ev_commit(out);
}

static void manual_ask_emit_audit(const manual_ask_run *run, const manual_ask_audit_spec *audit) {
    assist_manual_audited entry;
    memset(&entry, 0, sizeof entry);
    if (audit->pub_id != NULL) memcpy(entry.pub_id, audit->pub_id, ASSIST_ID_BYTES);
    entry.call_conn = run->call->ticket.conn;
    entry.person = run->call->ticket.person;
    entry.action = run->action;
    entry.caller = run->call->ticket.caller;
    entry.outcome = audit->outcome;
    entry.reason = audit->reason;
    (void)manual_ask_emit_audited(run->out, &entry);
}

void manual_ask_reply_text(const manual_ask_run *run, core_str_t text, uint8_t is_error,
                           const manual_ask_audit_spec *audit) {
    const manual_ask_answer answer = {.line = text};
    manual_ask_emit_audit(run, audit);
    manual_ask_send_rows(run->out, run->call->ticket.conn, &answer, is_error);
}

void manual_ask_reply_post(const manual_ask_run *run, core_str_t head, core_str_t post,
                           const manual_ask_audit_spec *audit) {
    const manual_ask_answer answer = {.line = head, .post = post};
    manual_ask_emit_audit(run, audit);
    manual_ask_send_rows(run->out, run->call->ticket.conn, &answer, 0u);
}

void manual_ask_refuse(const manual_ask_run *run, const uint8_t *pub_id, const char *word,
                       const manual_ask_audit_spec *audit) {
    manual_ask_audit_spec filled = *audit;
    if (pub_id != NULL) filled.pub_id = pub_id;
    manual_ask_reply_text(run, core_str_from_cstr(word), 1u, &filled);
}

void manual_ask_reply_broken(const call_request *call, ev_out *out, uint8_t action) {
    assist_manual_audited entry;
    memset(&entry, 0, sizeof entry);
    entry.call_conn = call->ticket.conn;
    entry.person = call->ticket.person;
    entry.action = action;
    entry.caller = call->ticket.caller;
    entry.outcome = ASSIST_AUDIT_REFUSED;
    entry.reason = MANUAL_ASK_REASON_UNAVAILABLE;
    (void)manual_ask_emit_audited(out, &entry);
    const manual_ask_answer answer = {.line = core_str_from_cstr("unavailable")};
    manual_ask_send_rows(out, call->ticket.conn, &answer, 1u);
}

static bool manual_ask_send_blob_parts(const manual_ask_run *run, const unsigned char *bytes, uint32_t len,
                                       uint64_t stream) {
    io_blob_part part = {.starts = run->call->starts, .stream = stream, .index = 0u, .bytes = len};
    io_blob_close close_ev = {.starts = run->call->starts, .stream = stream, .parts = 1u, .bytes = len};
    unsigned char *tail = manual_ask_emit_blob_part(run->out, &part, len);
    if (tail == NULL) return false;
    memcpy(tail, bytes, len);
    ev_commit(run->out);
    return manual_ask_emit_blob_close(run->out, &close_ev);
}

bool manual_ask_emit_text_blob(const manual_ask_run *run, const unsigned char *bytes, uint32_t len,
                               uint8_t out_hash[IO_HASH_BYTES]) {
    uint64_t stream = 0u;
    if (!sha256_of(bytes, len, out_hash)) return false;
    if (len == 0u) return true;
    if (len > IO_BLOB_PART_MAX) return false;
    memcpy(&stream, out_hash, sizeof stream);
    return manual_ask_send_blob_parts(run, bytes, len, stream == 0u ? 1u : stream);
}

static void manual_ask_put_kv(json_writer_t *writer, const char *key, core_str_t value) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_string(writer, value);
}

static void manual_ask_put_hex(json_writer_t *writer, const char *key, const uint8_t *bytes, size_t len) {
    char hex[64];
    if (len > 32u) return;
    manual_ask_format_hex(bytes, len, hex);
    manual_ask_put_kv(writer, key, (core_str_t){hex, len * 2u});
}

static bool manual_ask_is_withdrawn(const posting_content_state *content, const uint8_t pub_id[ASSIST_ID_BYTES]) {
    const uint32_t slot = content == NULL ? POSTING_BOOK_PUBS : posting_book_find_pub(content->pubs, pub_id);
    return slot < POSTING_BOOK_PUBS && content->pubs[slot].sent.withdrawn_for != 0;
}

static void manual_ask_write_list_item(json_writer_t *writer, const posting_content_state *content, const manual_pack_summary *item) {
    json_w_begin_object(writer);
    manual_ask_put_hex(writer, "pub_id", item->pub_id, ASSIST_ID_BYTES);
    manual_ask_put_hex(writer, "post_id", item->post_id, ASSIST_ID_BYTES);
    json_w_key(writer, core_str_from_cstr("channel"));
    json_w_u64(writer, item->channel);
    json_w_key(writer, core_str_from_cstr("revision"));
    json_w_u64(writer, item->revision);
    json_w_key(writer, core_str_from_cstr("due_utc"));
    json_w_i64(writer, item->due_utc);
    json_w_key(writer, core_str_from_cstr("attempt"));
    json_w_u64(writer, item->attempt);
    json_w_key(writer, core_str_from_cstr("alerted"));
    json_w_bool(writer, item->alerted != 0u);
    if (manual_ask_is_withdrawn(content, item->pub_id)) manual_ask_put_kv(writer, "do", core_str_from_cstr(MANUAL_ASK_WITHDRAWN));
    json_w_end_object(writer);
}

static void manual_ask_write_list_body(json_writer_t *writer, const manual_ask_list_json *spec) {
    const manual_summary_page *page = spec->page;
    manual_ask_put_kv(writer, "status", core_str_from_cstr("ok"));
    json_w_key(writer, core_str_from_cstr("total"));
    json_w_u64(writer, page->total);
    json_w_key(writer, core_str_from_cstr("offset"));
    json_w_u64(writer, spec->offset);
    json_w_key(writer, core_str_from_cstr("items"));
    json_w_begin_array(writer);
    for (size_t idx = 0u; idx < page->cap && idx < page->total; idx++) {
        manual_ask_write_list_item(writer, spec->content, &page->items[idx]);
    }
    json_w_end_array(writer);
}

bool manual_ask_build_list_json(char *buf, size_t cap, const manual_ask_list_json *spec, core_str_t *out) {
    core_buf_t target;
    json_writer_t writer;
    if (spec == NULL || spec->page == NULL || !core_buf_init(&target, buf, cap) || !json_w_init(&writer, &target)) {
        return false;
    }
    json_w_begin_object(&writer);
    manual_ask_write_list_body(&writer, spec);
    json_w_end_object(&writer);
    if (!json_w_done(&writer)) return false;
    *out = core_buf_str(&target);
    return true;
}

static void manual_ask_write_pack_images(json_writer_t *writer, const posting_content_view *content) {
    uint8_t count = content->image_count <= POSTING_CONTENT_IMAGES_MAX ? content->image_count : POSTING_CONTENT_IMAGES_MAX;
    json_w_key(writer, core_str_from_cstr("images"));
    json_w_begin_array(writer);
    for (uint8_t idx = 0u; idx < count; idx++) {
        const posting_content_image *img = &content->images[idx];
        json_w_begin_object(writer);
        manual_ask_put_kv(writer, "variant", (core_str_t){img->variant, img->variant_len});
        manual_ask_put_kv(writer, "url", img->has_url != 0u ? (core_str_t){img->url, img->url_len} : (core_str_t){"", 0u});
        json_w_end_object(writer);
    }
    json_w_end_array(writer);
}

static void manual_ask_write_pack_head(json_writer_t *writer, const manual_ask_pack_json *spec) {
    manual_ask_put_kv(writer, "status", core_str_from_cstr("ok"));
    manual_ask_put_hex(writer, "pub_id", spec->summary->pub_id, ASSIST_ID_BYTES);
    manual_ask_put_hex(writer, "post_id", spec->summary->post_id, ASSIST_ID_BYTES);
    json_w_key(writer, core_str_from_cstr("channel"));
    json_w_u64(writer, spec->summary->channel);
    manual_ask_put_kv(writer, "site", spec->site);
    json_w_key(writer, core_str_from_cstr("revision"));
    json_w_u64(writer, spec->summary->revision);
    json_w_key(writer, core_str_from_cstr("due_utc"));
    json_w_i64(writer, spec->summary->due_utc);
    manual_ask_put_hex(writer, "approval_hash", spec->summary->approval_hash, ASSIST_HASH_BYTES);
    manual_ask_put_hex(writer, "text_hash", spec->text_hash, ASSIST_HASH_BYTES);
    json_w_key(writer, core_str_from_cstr("text_bytes"));
    json_w_u64(writer, spec->text_bytes);
    json_w_key(writer, core_str_from_cstr("title_max_chars"));
    json_w_u64(writer, spec->title_max_chars);
    json_w_key(writer, core_str_from_cstr("text_max_chars"));
    json_w_u64(writer, spec->text_max_chars);
}

bool manual_ask_build_pack_json(char *buf, size_t cap, const manual_ask_pack_json *spec, core_str_t *out) {
    core_buf_t target;
    json_writer_t writer;
    if (!core_buf_init(&target, buf, cap) || !json_w_init(&writer, &target)) return false;
    json_w_begin_object(&writer);
    manual_ask_write_pack_head(&writer, spec);
    manual_ask_write_pack_images(&writer, spec->content);
    json_w_key(&writer, core_str_from_cstr("checklist"));
    json_w_begin_array(&writer);
    for (uint8_t idx = 0u; idx < spec->checklist_count && idx < MANUAL_CHECK_MAX; idx++) {
        json_w_u64(&writer, spec->checklist[idx]);
    }
    json_w_end_array(&writer);
    json_w_end_object(&writer);
    if (!json_w_done(&writer)) return false;
    *out = core_buf_str(&target);
    return true;
}

bool manual_ask_build_posted_json(char *buf, size_t cap, const manual_ask_posted_json *spec, core_str_t *out) {
    core_buf_t target;
    json_writer_t writer;
    if (!core_buf_init(&target, buf, cap) || !json_w_init(&writer, &target)) return false;
    json_w_begin_object(&writer);
    manual_ask_put_kv(&writer, "status", core_str_from_cstr("ok"));
    json_w_key(&writer, core_str_from_cstr("duplicate"));
    json_w_bool(&writer, spec->duplicate);
    manual_ask_put_hex(&writer, "pub_id", spec->pub_id, ASSIST_ID_BYTES);
    manual_ask_put_kv(&writer, "url", spec->url);
    json_w_end_object(&writer);
    if (!json_w_done(&writer)) return false;
    *out = core_buf_str(&target);
    return true;
}

bool manual_ask_build_skip_json(char *buf, size_t cap, const manual_ask_skip_json *spec, core_str_t *out) {
    core_buf_t target;
    json_writer_t writer;
    if (spec == NULL || spec->pub_id == NULL || !core_buf_init(&target, buf, cap) || !json_w_init(&writer, &target)) {
        return false;
    }
    json_w_begin_object(&writer);
    manual_ask_put_kv(&writer, "status", core_str_from_cstr("ok"));
    manual_ask_put_hex(&writer, "pub_id", spec->pub_id, ASSIST_ID_BYTES);
    json_w_key(&writer, core_str_from_cstr("reason"));
    json_w_u64(&writer, spec->reason);
    json_w_end_object(&writer);
    if (!json_w_done(&writer)) return false;
    *out = core_buf_str(&target);
    return true;
}
