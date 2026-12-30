#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/posting/assist/manual_ask/src/manual_ask_internal.h"

static const char *const MANUAL_ASK_LIST_KEYS[2] = {"offset", "limit"};
static const char *const MANUAL_ASK_PACK_KEYS[1] = {"pub_id"};
static const char *const MANUAL_ASK_POSTED_KEYS[3] = {"pub_id", "url", "checklist_checked"};
static const char *const MANUAL_ASK_SKIP_KEYS[2] = {"pub_id", "close_reason"};

static const args_field FIELD_OFFSET = {.name = "offset", .wrong = "bad", .bad = "bad",
                                        .low = 0, .high = MANUAL_ASK_LIST_OFFSET_MAX};
static const args_field FIELD_LIMIT = {.name = "limit", .wrong = "bad", .bad = "bad",
                                       .low = 1, .high = MANUAL_ASK_LIST_LIMIT_MAX};
static const args_field FIELD_PUB_ID = {.name = "pub_id", .missing = "bad", .wrong = "bad", .bad = "bad"};
static const args_field FIELD_URL = {.name = "url", .missing = "bad", .wrong = "bad", .bad = "bad"};
static const args_field FIELD_CHECKED = {.name = "checklist_checked", .wrong = "bad", .bad = "bad"};
static const args_field FIELD_REASON = {.name = "close_reason", .missing = "bad", .wrong = "bad", .bad = "bad",
                                        .low = ASSIST_MANUAL_CLOSE_CANCELLED, .high = ASSIST_MANUAL_CLOSE_OTHER};

static bool manual_ask_read_pub_id(args_reader *reader, uint8_t pub_id[ASSIST_ID_BYTES]) {
    core_str_t text = {0};
    if (args_string(reader, &FIELD_PUB_ID, &text) != ARGS_GIVEN) return false;
    return manual_ask_parse_hex(text, pub_id, ASSIST_ID_BYTES);
}

static bool manual_ask_parse_list(args_reader *reader, uint64_t *offset, uint64_t *limit) {
    args_keys keys = {.names = MANUAL_ASK_LIST_KEYS, .count = sizeof MANUAL_ASK_LIST_KEYS / sizeof MANUAL_ASK_LIST_KEYS[0]};
    args_rc got_off;
    args_rc got_lim;
    *offset = 0u;
    *limit = MANUAL_ASK_LIST_LIMIT_MAX;
    args_known(reader, &keys);
    got_off = args_u64(reader, &FIELD_OFFSET, offset);
    got_lim = args_u64(reader, &FIELD_LIMIT, limit);
    if (got_off == ARGS_FAILED || got_lim == ARGS_FAILED) return false;
    return !args_failing(reader);
}

static bool manual_ask_list_json_of(const manual_ask_run *run, manual_summary_page *all_page,
                                    uint64_t offset, uint64_t limit) {
    manual_summary_page sub_page = {.total = all_page->total};
    core_str_t body = {NULL, 0u};
    manual_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_ALLOWED, .reason = MANUAL_ASK_REASON_OK};
    sub_page.items = offset < all_page->total ? &all_page->items[offset] : NULL;
    sub_page.cap = offset < all_page->total ? all_page->total - (size_t)offset : 0u;
    if (sub_page.cap > (size_t)limit) sub_page.cap = (size_t)limit;
    manual_ask_list_json list_spec = {.page = &sub_page, .offset = (size_t)offset};
    if (!manual_ask_build_list_json(run->scratch->json, sizeof run->scratch->json, &list_spec, &body)) {
        return false;
    }
    manual_ask_reply_text(run, body, 0u, &audit);
    return true;
}

void manual_ask_do_list(const manual_ask_run *run) {
    uint64_t offset = 0u;
    uint64_t limit = 0u;
    manual_summary_page all_page = {.items = run->scratch->summaries, .cap = MANUAL_OPEN_CAP};
    manual_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_INVALID, .reason = MANUAL_ASK_REASON_BAD_ARGS};
    if (!manual_ask_parse_list(run->reader, &offset, &limit)) {
        manual_ask_refuse(run, NULL, "invalid_argument", &audit); return;
    }
    all_page.total = manual_open_list(run->facts.manual, &all_page);
    if (!manual_ask_list_json_of(run, &all_page, offset, limit)) {
        audit = (manual_ask_audit_spec){.outcome = ASSIST_AUDIT_REFUSED, .reason = MANUAL_ASK_REASON_UNAVAILABLE};
        manual_ask_refuse(run, NULL, "unavailable", &audit);
    }
}

static uint8_t manual_ask_fill_checklist(const posting_content_view *content, uint8_t checklist[MANUAL_CHECK_MAX]) {
    uint8_t count = 0u;
    checklist[count] = MANUAL_CHECK_TEXT_PASTED;
    count += 1u;
    if (content->image_count > 0u) { checklist[count] = MANUAL_CHECK_IMAGES_IN_ORDER; count += 1u; }
    checklist[count] = MANUAL_CHECK_DATE_TIME_SET;
    count += 1u;
    checklist[count] = MANUAL_CHECK_LINK_CHECKED;
    count += 1u;
    return count;
}

static bool manual_ask_pack_content_ok(const manual_ask_run *run, const manual_pack_summary *summary) {
    posting_content_view *content = &run->scratch->content;
    uint8_t check_hash[EDITORIAL_HASH_BYTES];
    if (!posting_content_lookup(run->facts.content, summary->pub_id, content)) return false;
    if (content->approved == 0u || content->pictures_why != 0u || content->revision != summary->revision) return false;
    if (memcmp(content->post_id, summary->post_id, ASSIST_ID_BYTES) != 0) return false;
    if (!posting_content_post_hash(run->facts.content, summary->post_id, summary->revision, check_hash)) return false;
    if (memcmp(check_hash, summary->approval_hash, ASSIST_HASH_BYTES) != 0) return false;
    return content->text.len <= EDITORIAL_TEXT_MAX;
}

static manual_ask_pack_json manual_ask_pack_spec(const manual_ask_run *run, const manual_pack_summary *summary) {
    const manual_ask_site limits = manual_ask_limits_of(run->facts.state, summary->channel);
    return (manual_ask_pack_json){.summary = summary, .content = &run->scratch->content,
                                  .site = manual_ask_site_name(run->facts.state, summary->channel),
                                  .title_max_chars = limits.title_max_chars, .text_max_chars = limits.text_max_chars,
                                  .checklist = run->scratch->checklist};
}

static void manual_ask_send_pack(const manual_ask_run *run, const manual_pack_summary *summary) {
    posting_content_view *content = &run->scratch->content;
    manual_ask_pack_json spec = manual_ask_pack_spec(run, summary);
    const unsigned char *text_ptr = (const unsigned char *)(content->text.ptr != NULL ? content->text.ptr : "");
    core_str_t body = {NULL, 0u};
    manual_ask_audit_spec audit = {.pub_id = summary->pub_id, .outcome = ASSIST_AUDIT_REFUSED,
                                   .reason = MANUAL_ASK_REASON_UNAVAILABLE};
    if (!core_narrow_u32(content->text.len, &spec.text_bytes) ||
        !manual_ask_emit_text_blob(run, text_ptr, spec.text_bytes, spec.text_hash)) {
        manual_ask_refuse(run, summary->pub_id, "unavailable", &audit); return;
    }
    spec.checklist_count = manual_ask_fill_checklist(content, run->scratch->checklist);
    if (!manual_ask_build_pack_json(run->scratch->json, sizeof run->scratch->json, &spec, &body)) {
        manual_ask_refuse(run, summary->pub_id, "unavailable", &audit); return;
    }
    audit.outcome = ASSIST_AUDIT_ALLOWED; audit.reason = MANUAL_ASK_REASON_OK;
    manual_ask_reply_post(run, body, content->text, &audit);
}

void manual_ask_do_pack(const manual_ask_run *run) {
    args_keys keys = {.names = MANUAL_ASK_PACK_KEYS, .count = 1u};
    uint8_t pub_id[ASSIST_ID_BYTES] = {0};
    manual_pack_summary summary;
    manual_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_INVALID, .reason = MANUAL_ASK_REASON_BAD_ARGS};
    args_known(run->reader, &keys);
    if (!manual_ask_read_pub_id(run->reader, pub_id) || args_failing(run->reader)) {
        manual_ask_refuse(run, NULL, "invalid_argument", &audit); return;
    }
    if (!manual_pack_of(run->facts.manual, pub_id, &summary)) {
        audit = (manual_ask_audit_spec){.outcome = ASSIST_AUDIT_NOT_FOUND, .reason = MANUAL_ASK_REASON_NOT_FOUND};
        manual_ask_refuse(run, pub_id, "not_found", &audit); return;
    }
    if (!manual_ask_pack_content_ok(run, &summary)) {
        audit = (manual_ask_audit_spec){.outcome = ASSIST_AUDIT_REFUSED, .reason = MANUAL_ASK_REASON_BAD_CONTENT};
        manual_ask_refuse(run, pub_id, "bad_content", &audit); return;
    }
    manual_ask_send_pack(run, &summary);
}

static bool manual_ask_parse_posted(const manual_ask_run *run, uint8_t pub_id[ASSIST_ID_BYTES], uint16_t *url_len) {
    args_keys keys = {.names = MANUAL_ASK_POSTED_KEYS, .count = sizeof MANUAL_ASK_POSTED_KEYS / sizeof MANUAL_ASK_POSTED_KEYS[0]};
    core_str_t url = {0};
    bool checked = true;
    args_rc got_checked;
    args_known(run->reader, &keys);
    if (!manual_ask_read_pub_id(run->reader, pub_id)) return false;
    if (args_string(run->reader, &FIELD_URL, &url) != ARGS_GIVEN) return false;
    got_checked = args_bool(run->reader, &FIELD_CHECKED, &checked);
    if (got_checked == ARGS_FAILED || args_failing(run->reader)) return false;
    if (url.len == 0u || url.len > ASSIST_URL_MAX || !core_narrow_u16(url.len, url_len)) return false;
    memcpy(run->scratch->url, url.ptr, url.len);
    if (got_checked == ARGS_GIVEN && !checked) {
        manual_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_INVALID, .reason = MANUAL_ASK_REASON_CHECKLIST};
        manual_ask_refuse(run, pub_id, "checklist_unchecked", &audit);
        return false;
    }
    return true;
}

static void manual_ask_send_posted_ok(const manual_ask_run *run, const uint8_t pub_id[ASSIST_ID_BYTES],
                                      uint16_t url_len, bool duplicate) {
    manual_ask_posted_json spec = {.pub_id = pub_id, .url = {run->scratch->url, url_len}, .duplicate = duplicate};
    core_str_t body = {NULL, 0u};
    manual_ask_audit_spec audit = {.pub_id = pub_id, .outcome = ASSIST_AUDIT_ALLOWED,
                                   .reason = duplicate ? MANUAL_ASK_REASON_REPEAT_OK : MANUAL_ASK_REASON_OK};
    if (!manual_ask_build_posted_json(run->scratch->json, sizeof run->scratch->json, &spec, &body)) {
        audit = (manual_ask_audit_spec){.outcome = ASSIST_AUDIT_REFUSED, .reason = MANUAL_ASK_REASON_UNAVAILABLE};
        manual_ask_refuse(run, pub_id, "unavailable", &audit); return;
    }
    manual_ask_reply_text(run, body, 0u, &audit);
}

static bool manual_ask_emit_link_outcome(const manual_ask_run *run, const manual_outcome *outcome, uint16_t url_len) {
    for (uint8_t idx = 0u; idx < outcome->emit_count && idx < MANUAL_EMIT_MAX; idx++) {
        if (outcome->emits[idx].kind != ASSIST_MANUAL_LINK_RECORDED) continue;
        if (outcome->emits[idx].len != ASSIST_MANUAL_LINK_RECORDED_BYTES + (uint32_t)url_len) continue;
        assist_manual_link_recorded link;
        unsigned char *tail;
        memcpy(&link, outcome->emits[idx].payload, sizeof link);
        tail = manual_ask_emit_link_recorded(run->out, &link, url_len);
        if (tail == NULL) return false;
        memcpy(tail, run->scratch->url, url_len);
        ev_commit(run->out);
        return true;
    }
    return false;
}

static bool manual_ask_posted_history_gate(const manual_ask_run *run, const uint8_t pub_id[ASSIST_ID_BYTES],
                                           uint16_t url_len) {
    manual_history_view *hist = &run->scratch->history;
    manual_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_REFUSED, .reason = MANUAL_ASK_REASON_CONFLICT};
    if (!manual_history_of(run->facts.manual, pub_id, hist)) return true;
    if (hist->state == MANUAL_PACK_LINKED) {
        if (hist->url_bytes == url_len && memcmp(hist->url, run->scratch->url, url_len) == 0) {
            manual_ask_send_posted_ok(run, pub_id, url_len, true);
            return false;
        }
        manual_ask_refuse(run, pub_id, "already_posted", &audit);
        return false;
    }
    manual_ask_refuse(run, pub_id, "already_closed", &audit);
    return false;
}

static void manual_ask_commit_posted(const manual_ask_run *run, const uint8_t pub_id[ASSIST_ID_BYTES],
                                     uint16_t url_len) {
    manual_link_req req = {0};
    manual_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_NOT_FOUND, .reason = MANUAL_ASK_REASON_NOT_FOUND};
    memcpy(req.pub_id, pub_id, ASSIST_ID_BYTES);
    req.now_utc = run->now_utc;
    req.person = run->call->ticket.person;
    req.url_bytes = url_len;
    req.url = run->scratch->url;
    if (!manual_record_link(run->facts.manual, &req, &run->scratch->link_view, &run->scratch->outcome) ||
        run->scratch->outcome.status != MANUAL_OUTCOME_ACCEPTED) {
        manual_ask_refuse(run, pub_id, "not_found", &audit);
        return;
    }
    if (manual_ask_emit_link_outcome(run, &run->scratch->outcome, url_len)) {
        manual_ask_send_posted_ok(run, pub_id, url_len, false);
    }
}

void manual_ask_do_posted(const manual_ask_run *run) {
    uint8_t pub_id[ASSIST_ID_BYTES] = {0};
    uint16_t url_len = 0u;
    manual_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_INVALID, .reason = MANUAL_ASK_REASON_BAD_ARGS};
    if (!manual_ask_parse_posted(run, pub_id, &url_len)) {
        if (url_len == 0u) {
            manual_ask_refuse(run, manual_ask_all_zero(pub_id, ASSIST_ID_BYTES) ? NULL : pub_id,
                              "invalid_argument", &audit);
        }
        return;
    }
    if (!manual_url_valid(run->scratch->url, url_len)) {
        audit.reason = MANUAL_ASK_REASON_BAD_URL;
        manual_ask_refuse(run, pub_id, "invalid_url", &audit);
        return;
    }
    if (!manual_ask_posted_history_gate(run, pub_id, url_len)) return;
    manual_ask_commit_posted(run, pub_id, url_len);
}

static bool manual_ask_parse_skip(const manual_ask_run *run, uint8_t pub_id[ASSIST_ID_BYTES], uint8_t *reason) {
    args_keys keys = {.names = MANUAL_ASK_SKIP_KEYS, .count = sizeof MANUAL_ASK_SKIP_KEYS / sizeof MANUAL_ASK_SKIP_KEYS[0]};
    uint64_t raw = 0u;
    args_known(run->reader, &keys);
    if (!manual_ask_read_pub_id(run->reader, pub_id)) return false;
    if (args_u64(run->reader, &FIELD_REASON, &raw) != ARGS_GIVEN || args_failing(run->reader)) return false;
    return core_narrow_u8(raw, reason);
}

static bool manual_ask_emit_close_outcome(const manual_ask_run *run, const manual_outcome *outcome) {
    for (uint8_t idx = 0u; idx < outcome->emit_count && idx < MANUAL_EMIT_MAX; idx++) {
        if (outcome->emits[idx].kind != ASSIST_MANUAL_CLOSED) continue;
        if (outcome->emits[idx].len != sizeof(assist_manual_closed)) continue;
        assist_manual_closed closed;
        memcpy(&closed, outcome->emits[idx].payload, sizeof closed);
        return manual_ask_emit_closed(run->out, &closed);
    }
    return false;
}

static void manual_ask_send_skip_ok(const manual_ask_run *run, const uint8_t pub_id[ASSIST_ID_BYTES], uint8_t reason) {
    core_str_t body = {NULL, 0u};
    manual_ask_audit_spec audit = {.pub_id = pub_id, .outcome = ASSIST_AUDIT_ALLOWED, .reason = MANUAL_ASK_REASON_OK};
    manual_ask_skip_json spec = {.pub_id = pub_id, .reason = reason};
    if (!manual_ask_build_skip_json(run->scratch->json, sizeof run->scratch->json, &spec, &body)) {
        audit = (manual_ask_audit_spec){.outcome = ASSIST_AUDIT_REFUSED, .reason = MANUAL_ASK_REASON_UNAVAILABLE};
        manual_ask_refuse(run, pub_id, "unavailable", &audit); return;
    }
    manual_ask_reply_text(run, body, 0u, &audit);
}

static void manual_ask_commit_skip(const manual_ask_run *run, const uint8_t pub_id[ASSIST_ID_BYTES],
                                   uint8_t reason) {
    manual_close_req req = {.now_utc = run->now_utc, .person = run->call->ticket.person, .close_reason = reason};
    manual_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_NOT_FOUND, .reason = MANUAL_ASK_REASON_NOT_FOUND};
    memcpy(req.pub_id, pub_id, ASSIST_ID_BYTES);
    if (!manual_close_unposted(run->facts.manual, &req, &run->scratch->outcome) ||
        run->scratch->outcome.status != MANUAL_OUTCOME_ACCEPTED) {
        manual_ask_refuse(run, pub_id, "not_found", &audit);
        return;
    }
    if (manual_ask_emit_close_outcome(run, &run->scratch->outcome)) manual_ask_send_skip_ok(run, pub_id, reason);
}

void manual_ask_do_skip(const manual_ask_run *run) {
    uint8_t pub_id[ASSIST_ID_BYTES] = {0};
    uint8_t reason = 0u;
    manual_ask_audit_spec audit = {.outcome = ASSIST_AUDIT_INVALID, .reason = MANUAL_ASK_REASON_BAD_ARGS};
    if (!manual_ask_parse_skip(run, pub_id, &reason)) {
        manual_ask_refuse(run, NULL, "invalid_argument", &audit);
        return;
    }
    if (manual_history_of(run->facts.manual, pub_id, &run->scratch->history)) {
        audit = (manual_ask_audit_spec){.outcome = ASSIST_AUDIT_REFUSED, .reason = MANUAL_ASK_REASON_CONFLICT};
        manual_ask_refuse(run, pub_id,
                          run->scratch->history.state == MANUAL_PACK_LINKED ? "already_posted" : "already_closed",
                          &audit);
        return;
    }
    manual_ask_commit_skip(run, pub_id, reason);
}
