#include <string.h>

#include "systems/posting/editorial/form_setup/form_setup_words.h"
#include "systems/posting/editorial/posting_setup/src/posting_setup_internal.h"

static const char *const SHOW_KEYS[1] = {"section"};
static const char *const SECTION_NAMES[6] = {"all", "channels", "routes", "rules", "limits", "access"};

static const args_field FIELD_SECTION = {
    .name = "section", .wrong = "Refused: section must be all, channels, routes, rules, limits, or access.\n",
    .bad = "Refused: section must be all, channels, routes, rules, limits, or access.\n"};

static bool posting_setup_parse_section(args_reader *reader, uint8_t *out) {
    core_str_t sec = {0};
    args_rc got = args_string(reader, &FIELD_SECTION, &sec);
    if (got == ARGS_ABSENT) { *out = EDITORIAL_SETUP_SECTION_ALL; return true; }
    if (got != ARGS_GIVEN) return false;
    for (uint8_t idx = 0u; idx <= EDITORIAL_SETUP_SECTION_MAX; idx++) {
        if (core_str_eq(sec, core_str_from_cstr(SECTION_NAMES[idx]))) { *out = idx; return true; }
    }
    return false;
}

void posting_setup_do_show(posting_setup_run *run) {
    args_keys keys = {.names = SHOW_KEYS, .count = 1u};
    editorial_setup_show_wanted req = {0};
    (void)args_known(run->reader, &keys);
    if (!posting_setup_parse_section(run->reader, &req.section) || args_failing(run->reader)) {
        posting_setup_finish_fail(run, EDITORIAL_SETUP_OUTCOME_INVALID, POSTING_SETUP_REASON_BAD_ARGS,
                                  "Refused: section must be all, channels, routes, rules, limits, or access.\n");
        return;
    }
    req.call = *run->call;
    posting_setup_emit_audit(run, EDITORIAL_SETUP_OUTCOME_ALLOWED, POSTING_SETUP_REASON_OK);
    (void)posting_setup_emit_setup_show_wanted(run->out, &req);
}

static void posting_setup_buf_kv(posting_setup_buf *buf, const char *label, uint64_t value) {
    posting_setup_buf_cstr(buf, label);
    posting_setup_buf_u64(buf, value);
}

static void posting_setup_show_prefixes(posting_setup_buf *buf, const posting_content_state *content) {
    for (uint8_t channel = 1u; channel <= POSTING_CONTENT_CHANNELS_CAP; channel++) {
        core_str_t prefix = posting_route_prefix_of(&content->places, channel);
        if (prefix.len == 0u) continue;
        posting_setup_buf_kv(buf, "  picture prefix ch=", channel);
        posting_setup_buf_cstr(buf, ": ");
        posting_setup_buf_raw(buf, prefix.ptr, prefix.len);
        posting_setup_buf_raw(buf, "\n", 1u);
    }
}

static void posting_setup_show_channels(posting_setup_buf *buf, const posting_content_state *content) {
    posting_setup_buf_cstr(buf, "channels:\n");
    for (uint32_t idx = 0u; idx < POSTING_CONTENT_CHANNELS_CAP; idx++) {
        const posting_content_channel *chan = &content->channels[idx];
        if (chan->has_desc == 0u && chan->has_set == 0u) continue;
        posting_setup_buf_kv(buf, "  ch=", idx + 1u); posting_setup_buf_kv(buf, " mode=", chan->mode);
        posting_setup_buf_kv(buf, " enabled=", chan->enabled); posting_setup_buf_kv(buf, " desc=", chan->has_desc);
        posting_setup_buf_kv(buf, " service=", chan->desc.service); posting_setup_buf_kv(buf, " ids=", content->places.channel_route_ids[idx].present);
        if (content->places.channel_account[idx] == EDITORIAL_ACCOUNT_TEST) posting_setup_buf_cstr(buf, " account=TEST");
        posting_setup_buf_raw(buf, "\n", 1u);
    }
    posting_setup_show_prefixes(buf, content);
}

static void posting_setup_show_words(posting_setup_buf *buf, const posting_route_form *form, const char *lang) {
    core_buf_t text;
    if (buf->overflow || !core_buf_init(&text, buf->data + buf->used, buf->cap - buf->used)) return;
    form_setup_words(&text, form, lang);
    buf->used += core_buf_len(&text);
    buf->overflow = core_buf_overflow(&text);
}

static void posting_setup_show_form(posting_setup_buf *buf, const posting_content_state *content,
                                    const posting_route_row *route) {
    posting_route_form form;
    posting_setup_buf_cstr(buf, "    draft: ");
    if (!posting_route_form_of(&content->places, route->route_id, route->channel, &form)) {
        posting_setup_buf_cstr(buf, "as before\n");
        return;
    }
    posting_setup_show_words(buf, &form, route->lang);
    posting_setup_buf_raw(buf, "\n", 1u);
}

static void posting_setup_show_routes(posting_setup_buf *buf, const posting_content_state *content) {
    posting_setup_buf_cstr(buf, "routes:\n");
    for (uint32_t idx = 0u; idx < POSTING_CONTENT_ROUTES_CAP; idx++) {
        const posting_route_row *route = &content->places.routes[idx];
        if (route->used == 0u) continue;
        posting_setup_buf_kv(buf, "  route=", route->route_id); posting_setup_buf_kv(buf, " ch=", route->channel);
        posting_setup_buf_kv(buf, " brand=", route->brand); posting_setup_buf_kv(buf, " mask=", route->kind_mask);
        posting_setup_buf_kv(buf, " enabled=", route->enabled); posting_setup_buf_cstr(buf, " lang=");
        posting_setup_buf_raw(buf, route->lang, EDITORIAL_LANG_BYTES); posting_setup_buf_kv(buf, " ids=", content->places.route_slot_ids[idx].present);
        posting_setup_buf_kv(buf, " story=", posting_content_route_story_of(content, route->route_id, route->channel));
        posting_setup_buf_raw(buf, "\n", 1u);
        posting_setup_show_form(buf, content, route);
    }
}

static void posting_setup_show_rule_terms(posting_setup_buf *buf, const rules_state *rules, uint8_t digest[32]) {
    for (uint32_t idx = 0u; idx < RULES_TERMS_MAX; idx++) {
        if (rules->terms[idx].used != 1u || rules->terms[idx].length > RULES_TERM_BYTES_MAX) continue;
        posting_values_hash_bytes(rules->terms[idx].bytes, rules->terms[idx].length, digest);
        posting_setup_buf_cstr(buf, "  term_sha256="); posting_setup_buf_hex(buf, digest, 8u); posting_setup_buf_raw(buf, "\n", 1u);
    }
}

static void posting_setup_show_rules(posting_setup_buf *buf, const rules_state *rules, uint8_t digest[32]) {
    posting_setup_buf_kv(buf, "rules: zone=", rules->zone_set); posting_setup_buf_kv(buf, " quiet=", rules->quiet_count);
    posting_setup_buf_kv(buf, " terms=", rules->term_count); posting_setup_buf_kv(buf, " slots=", rules->scheduled_count);
    posting_setup_buf_raw(buf, "\n", 1u);
    for (uint32_t idx = 0u; idx < RULES_CHANNELS_MAX; idx++) {
        if (rules->channels[idx].channel == 0u) continue;
        posting_setup_buf_kv(buf, "  cadence ch=", idx + 1u); posting_setup_buf_kv(buf, " max_day=", rules->channels[idx].max_per_day);
        posting_setup_buf_kv(buf, " forbid_prices=", rules->channels[idx].forbid_prices); posting_setup_buf_raw(buf, "\n", 1u);
    }
    for (uint32_t idx = 0u; idx < RULES_CHANNELS_MAX; idx++) {
        if (rules->week_batch[idx] == 0u) continue;
        posting_setup_buf_kv(buf, "  week_batch ch=", idx + 1u); posting_setup_buf_cstr(buf, " enabled=1\n");
    }
    posting_setup_show_rule_terms(buf, rules, digest);
}

static void posting_setup_show_limits(posting_setup_buf *buf, const posting_setup_facts *facts, uint8_t digest[32]) {
    const posting_content_state *content = facts->content;
    posting_setup_buf_kv(buf, "limits: missed_limit_s=", schedule_missed_limit(facts->schedule));
    posting_setup_buf_kv(buf, " planning_window_days=", drafting_window_days(facts->drafting));
    posting_setup_buf_cstr(buf, " image_base=");
    if (content->has_image_base != 0u && content->image_base_bytes <= POSTING_CONTENT_IMAGE_BASE_MAX) {
        posting_values_hash_bytes(content->image_base, content->image_base_bytes, digest);
        posting_setup_buf_cstr(buf, "set sha256=");
        posting_setup_buf_hex(buf, digest, EDITORIAL_HASH_BYTES);
    } else {
        posting_setup_buf_cstr(buf, "unset");
    }
    posting_setup_buf_raw(buf, "\n", 1u);
}

static void posting_setup_show_access(posting_setup_buf *buf, const posting_ask_access *access) {
    posting_setup_buf_kv(buf, "access: editors=", posting_ask_editor_count(access));
    posting_setup_buf_kv(buf, " approvers=", posting_ask_approver_count(access));
    posting_setup_buf_raw(buf, "\n", 1u);
    for (uint32_t idx = 0u; idx < POSTING_ASK_EDITORS_CAP; idx++) {
        if (access->editors[idx].used == 0u || access->editors[idx].role == 0u) continue;
        posting_setup_buf_kv(buf, "  editor=", access->editors[idx].person);
        posting_setup_buf_kv(buf, " role=", access->editors[idx].role);
        posting_setup_buf_raw(buf, "\n", 1u);
    }
    for (uint32_t idx = 0u; idx < POSTING_ASK_APPROVERS_CAP; idx++) {
        if (access->approvers[idx].used == 0u || access->approvers[idx].enabled == 0u) continue;
        posting_setup_buf_kv(buf, "  approver=", access->approvers[idx].person);
        posting_setup_buf_raw(buf, "\n", 1u);
    }
}

static void posting_setup_fill_show(posting_setup_buf *buf, uint8_t section, const posting_setup_facts *facts,
                                    uint8_t digest[32]) {
    if (posting_values_want_section(section, EDITORIAL_SETUP_SECTION_CHANNELS)) posting_setup_show_channels(buf, facts->content);
    if (posting_values_want_section(section, EDITORIAL_SETUP_SECTION_ROUTES)) posting_setup_show_routes(buf, facts->content);
    if (posting_values_want_section(section, EDITORIAL_SETUP_SECTION_RULES)) posting_setup_show_rules(buf, facts->rules, digest);
    if (posting_values_want_section(section, EDITORIAL_SETUP_SECTION_LIMITS)) posting_setup_show_limits(buf, facts, digest);
    if (posting_values_want_section(section, EDITORIAL_SETUP_SECTION_ACCESS)) posting_setup_show_access(buf, facts->access);
    if (buf->overflow) { buf->cap += 16u; posting_setup_buf_cstr(buf, "truncated=1\n"); }
}

static void posting_setup_send_blob_ref(ev_out *out, uint64_t conn, posting_setup_scratch *scratch, uint32_t bytes) {
    posting_setup_buf ref = {.data = scratch->reply_buf, .cap = POSTING_SETUP_REPLY_BYTES};
    posting_setup_buf_cstr(&ref, "setup_show_blob: ");
    posting_setup_buf_hex(&ref, scratch->digest, EDITORIAL_HASH_BYTES);
    posting_setup_buf_kv(&ref, " bytes=", bytes);
    posting_setup_buf_raw(&ref, "\n", 1u);
    posting_setup_send_reply(out, conn, (core_str_t){ref.data, ref.used}, 0u);
}

static void posting_setup_reply_blob(ev_out *out, const editorial_setup_show_wanted *event,
                                     posting_setup_scratch *scratch, uint32_t bytes) {
    uint64_t stream = 0u;
    io_blob_part part;
    io_blob_close close_ev;
    unsigned char *tail;
    posting_values_hash_bytes(scratch->show_buf, bytes, scratch->digest);
    memcpy(&stream, scratch->digest, sizeof stream);
    if (stream == 0u) stream = 1u;
    part = (io_blob_part){.starts = event->call.starts, .stream = stream, .index = 0u, .bytes = bytes};
    tail = posting_setup_emit_io_blob_part(out, &part, bytes);
    if (tail == NULL) return;
    memcpy(tail, scratch->show_buf, bytes);
    ev_commit(out);
    close_ev = (io_blob_close){.starts = event->call.starts, .stream = stream, .parts = 1u, .bytes = bytes};
    (void)posting_setup_emit_io_blob_close(out, &close_ev);
    posting_setup_send_blob_ref(out, event->call.ticket.conn, scratch, bytes);
}

static bool posting_setup_show_facts(const ev_view *view, posting_setup_facts *facts) {
    *facts = (posting_setup_facts){
        .access = posting_setup_read_access(view), .rules = posting_setup_read_rules(view),
        .drafting = posting_setup_read_drafting(view), .schedule = posting_setup_read_schedule(view),
        .content = posting_setup_read_content(view)};
    return facts->access != NULL && facts->rules != NULL && facts->drafting != NULL &&
           facts->schedule != NULL && facts->content != NULL;
}

void posting_setup_on_setup_show_wanted(const ev_view *view, const ev_head *head,
                                        const editorial_setup_show_wanted *event, ev_out *out) {
    uint32_t room = 0u, used = 0u;
    posting_setup_scratch *scratch;
    posting_setup_facts facts;
    posting_setup_buf buf;
    (void)head;
    if (view == NULL || event == NULL || out == NULL) return;
    scratch = ev_scratch(out, &room);
    if (scratch == NULL || room < sizeof *scratch || !posting_setup_show_facts(view, &facts)) return;
    buf = (posting_setup_buf){.data = scratch->show_buf, .cap = POSTING_SETUP_SHOW_BYTES - 16u};
    posting_setup_fill_show(&buf, event->section, &facts, scratch->digest);
    if (!posting_values_narrow_u32(buf.used, &used)) return;
    if (used > POSTING_SETUP_INLINE_MAX) { posting_setup_reply_blob(out, event, scratch, used); return; }
    posting_setup_send_reply(out, event->call.ticket.conn, (core_str_t){buf.data, used}, 0u);
}
