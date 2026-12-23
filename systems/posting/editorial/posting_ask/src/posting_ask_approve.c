#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static uint8_t check_rules_for_post(const posting_ask_run *run, const posts_entry *entry) {
    core_str_t text = posts_text_of(run->facts.posts, entry->post_id);
    rules_post_text_req req;
    memset(&req, 0, sizeof req);
    req.bytes = (const uint8_t *)text.ptr;
    req.length = text.len;
    req.channel = entry->channel;
    rules_check_post_text(run->facts.rules, &req, &run->scratch->text_answer);
    if (run->scratch->text_answer.allowed == 1u) return POSTING_REASON_OK;
    return posting_ask_reason_from_rules(run->scratch->text_answer.reason);
}

static void copy_approve_wanted(editorial_approve_wanted *wanted, const editorial_post_approved *fact) {
    memset(wanted, 0, sizeof *wanted);
    memcpy(wanted->post_id, fact->post_id, EDITORIAL_ID_BYTES);
    wanted->revision = fact->revision;
    wanted->person = fact->person;
    memcpy(wanted->content_hash, fact->content_hash, EDITORIAL_HASH_BYTES);
    wanted->actor = POSTS_ACTOR_PERSON;
}

static uint8_t check_approve_via_posts(const posting_ask_run *run, const posting_request_pair *pair,
                                       const posts_entry *entry, editorial_approve_wanted *wanted) {
    uint8_t has_used = 0u;
    uint16_t used = posting_ask_used_fields_of(&run->facts, entry, &has_used);
    posts_approve_req req = {.cut_mask = posting_ask_cut_mask_of(&run->facts, entry),
                             .used_fields = used, .has_used_fields = has_used,
                             .actor = POSTS_ACTOR_PERSON, .again = run->scratch->approval.approve_again};
    editorial_post_approved fact;
    memcpy(req.fact.post_id, pair->post_id, EDITORIAL_ID_BYTES);
    req.fact.revision = entry->revision + req.again;
    req.fact.person = run->call->ticket.person;
    memcpy(req.fact.content_hash, pair->content_hash, EDITORIAL_HASH_BYTES);
    if (posts_approve(run->facts.posts, &req, &fact, &run->scratch->rejected)) {
        copy_approve_wanted(wanted, &fact);
        return POSTING_REASON_OK;
    }
    if (run->scratch->rejected.reason == EDITORIAL_REJECTED_BAD_RULE) return POSTING_REASON_STALE_HASH;
    return run->scratch->rejected.reason;
}

static uint8_t check_desk_for_post(const posting_ask_run *run, const posts_entry *entry) {
    const publications_channel *channel = publications_channel_of(run->facts.pubs, entry->channel);
    publications_desk_sources sources;
    if (channel == NULL || channel->mode != EDITORIAL_MODE_DESK) return POSTING_REASON_OK;
    sources = (publications_desk_sources){.posts = run->facts.posts, .drafting = run->facts.drafting,
                                          .rules = run->facts.rules, .work = run->scratch->desk_work,
                                          .work_cap = sizeof run->scratch->desk_work,
                                          .tickets = run->scratch->desk_tickets};
    if (!publications_check_desk_post(&sources, entry->post_id, &run->scratch->desk_result, NULL)) {
        return POSTING_REASON_OK;
    }
    if (run->scratch->desk_result.status == POSTING_DESK_JSON_UNTYPEABLE) return POSTING_REASON_DESK_UNTYPEABLE;
    if (run->scratch->desk_result.status == POSTING_DESK_JSON_TOO_LONG) return POSTING_REASON_DESK_TOO_LONG;
    return POSTING_REASON_OK;
}

static uint8_t check_approval(const posting_ask_run *run, const posting_request_pair *pair, const posts_entry *entry) {
    approval_words_post post = posting_ask_words_post(run, entry);
    return approval_words_check(&post, pair->content_hash, &run->scratch->approval);
}

static uint8_t check_draft(const posting_ask_run *run, const posting_request_pair *pair, const posts_entry *entry,
                           editorial_approve_wanted *wanted) {
    if (drafting_is_behind(run->facts.drafting, run->facts.content, entry->post_id)) return POSTING_REASON_DRAFT_BEHIND;
    return check_approve_via_posts(run, pair, entry, wanted);
}

uint8_t posting_ask_check_approve_one(const posting_ask_run *run, const posting_request_pair *pair,
                                      editorial_approve_wanted *wanted, uint32_t *out_rev) {
    const posts_entry *entry = posts_find(run->facts.posts, pair->post_id);
    uint8_t least = 0u;
    uint8_t reason;
    if (entry == NULL) return POSTING_REASON_POST_NOT_FOUND;
    reason = check_approval(run, pair, entry);
    *out_rev = entry->revision + run->scratch->approval.approve_again;
    if (entry->state != EDITORIAL_POST_DRAFT && run->scratch->approval.approve_again == 0) return POSTING_REASON_BAD_TRANSITION;
    if (reason != POSTING_REASON_OK) return reason;
    reason = check_draft(run, pair, entry, wanted);
    if (reason != POSTING_REASON_OK) return reason;
    reason = check_rules_for_post(run, entry);
    if (reason != POSTING_REASON_OK) return reason;
    if (run->scratch->approval.edits_live == 0 && posting_ask_pictures_missing(&run->facts, entry, &least)) return POSTING_REASON_TOO_FEW_PICTURES;
    return check_desk_for_post(run, entry);
}

static void refuse_desk_untypeable(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posting_desk_json_result *res = &run->scratch->desk_result;
    const char *field = res->first_field != NULL ? res->first_field : "unknown";
    size_t flen = strlen(field);
    size_t clamped = res->untypeable_count > UINT16_MAX ? UINT16_MAX : res->untypeable_count;
    uint16_t count_u16 = 0u;
    uint16_t tail_len = 0u;
    posting_ask_answer_spec spec;
    if (!posting_values_narrow_u16(clamped, &count_u16) || !posting_values_narrow_u16(flen, &tail_len)) return;
    spec = (posting_ask_answer_spec){.post_id = post_id, .revision = res->untypeable_count, .count = count_u16,
                                     .outcome = POSTING_OUTCOME_REFUSED, .audit_outcome = POSTING_AUDIT_REFUSED,
                                     .reason = POSTING_REASON_DESK_UNTYPEABLE, .tail = field, .tail_bytes = tail_len};
    posting_ask_emit_reply(run, &spec);
}

static bool draft_again(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posts_entry *entry = posts_find(run->facts.posts, post_id);
    core_str_t text = posts_text_of(run->facts.posts, post_id);
    editorial_post_drafted *draft = &run->scratch->draft_fact;
    editorial_draft_wanted wanted;
    unsigned char *tail;
    if (entry == NULL) return false;
    *draft = (editorial_post_drafted){.revision = entry->revision + 1u, .editor = run->call->ticket.person,
                                      .text_bytes = entry->text_bytes, .image_count = entry->image_count};
    posting_ask_copy_identity(draft, entry);
    memcpy(draft->images, entry->images, EDITORIAL_IMAGES_BYTES);
    posting_ask_pack_edit(&wanted, draft);
    tail = posting_ask_emit_edit_wanted(run->out, &wanted, draft->text_bytes);
    if (tail == NULL) return false;
    if (text.len > 0) memcpy(tail, text.ptr, text.len);
    ev_commit(run->out);
    return true;
}

static bool emit_approval(const posting_ask_run *run, const editorial_approve_wanted *wanted) {
    if (run->scratch->approval.approve_again != 0 && !draft_again(run, wanted->post_id)) return false;
    return posting_ask_emit_approve_wanted(run->out, wanted);
}

static void finish_single_approve(const posting_ask_run *run, const posting_request_pair *pair) {
    editorial_approve_wanted wanted;
    uint32_t rev = 0;
    uint8_t reason = posting_ask_check_approve_one(run, pair, &wanted, &rev);
    uint8_t outcome = reason == POSTING_REASON_POST_NOT_FOUND ? POSTING_OUTCOME_NOT_FOUND : POSTING_OUTCOME_REFUSED;
    posting_ask_answer_spec spec;
    if (reason == POSTING_REASON_DESK_UNTYPEABLE) { refuse_desk_untypeable(run, pair->post_id); return; }
    if (reason == POSTING_REASON_TOO_FEW_PICTURES) {
        posting_ask_refuse_pictures(run, pair->post_id);
        return;
    }
    if (reason == POSTING_REASON_APPROVAL_REFUSED &&
        posting_ask_say_approval(run, posts_find(run->facts.posts, pair->post_id), "Not approved: ")) return;
    if (reason != POSTING_REASON_OK) { posting_ask_refuse(run, pair->post_id, outcome, reason); return; }
    if (!emit_approval(run, &wanted)) return;
    spec = (posting_ask_answer_spec){.post_id = pair->post_id, .revision = rev,
                                     .outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED};
    posting_ask_emit_reply(run, &spec);
}

void posting_ask_do_approve(const posting_ask_run *run) {
    posting_request_pair pair;
    if (!posting_request_read_pair(run->reader, &pair)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        return;
    }
    finish_single_approve(run, &pair);
}

static void put_batch_byte(char *dst, uint16_t *used, char value) {
    size_t next = (size_t)*used + 1u;
    dst[*used] = value;
    (void)posting_values_narrow_u16(next, used);
}

static void put_batch_digit(char *dst, uint16_t *used, uint32_t digit) {
    static const char digits[10] = "0123456789";
    if (digit < 10u) put_batch_byte(dst, used, digits[digit]);
}

static void put_batch_u32(char *dst, uint16_t *used, uint32_t value) {
    char temp[10];
    size_t count = 0u;
    if (value == 0u) { put_batch_byte(dst, used, '0'); return; }
    while (value > 0u && count < sizeof temp) {
        temp[count] = "0123456789"[value % 10u];
        count += 1u;
        value /= 10u;
    }
    while (count > 0u) { count -= 1u; put_batch_byte(dst, used, temp[count]); }
}

static void append_batch_desk_info(char *dst, uint16_t *used, const posting_desk_json_result *res) {
    const char *field = res->first_field != NULL ? res->first_field : "unknown";
    size_t flen = strlen(field);
    if ((size_t)*used + flen + 14u > EDITORIAL_POSTING_TAIL_MAX) return;
    put_batch_byte(dst, used, ' ');
    put_batch_u32(dst, used, res->untypeable_count);
    put_batch_byte(dst, used, ' ');
    for (size_t idx = 0u; idx < flen; idx++) put_batch_byte(dst, used, field[idx]);
}

static void append_batch_pictures(const posting_ask_run *run, char *dst, uint16_t *used,
                                  const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posts_entry *entry = posts_find(run->facts.posts, post_id);
    uint8_t least = 0u;
    if (entry == NULL || !posting_ask_pictures_missing(&run->facts, entry, &least)) return;
    put_batch_byte(dst, used, ' ');
    put_batch_u32(dst, used, entry->image_count);
    put_batch_byte(dst, used, ' ');
    put_batch_u32(dst, used, least);
}

static void append_batch_line(const posting_ask_run *run, posting_ask_batch_counts *counts,
                              const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t reason) {
    char *dst = run->scratch->answer_tail;
    uint16_t used = counts->tail_used;
    size_t next_used = (size_t)used + 32u;
    if ((size_t)used + 64u > EDITORIAL_POSTING_TAIL_MAX) return;
    posting_fields_format_hex(post_id, EDITORIAL_ID_BYTES, dst + used);
    if (!posting_values_narrow_u16(next_used, &used)) return;
    put_batch_byte(dst, &used, ' ');
    put_batch_byte(dst, &used, reason == POSTING_REASON_OK ? '1' : '0');
    put_batch_byte(dst, &used, ' ');
    if (reason >= 10u) put_batch_digit(dst, &used, reason / 10u);
    put_batch_digit(dst, &used, reason % 10u);
    if (reason == POSTING_REASON_DESK_UNTYPEABLE) append_batch_desk_info(dst, &used, &run->scratch->desk_result);
    if (reason == POSTING_REASON_TOO_FEW_PICTURES) append_batch_pictures(run, dst, &used, post_id);
    put_batch_byte(dst, &used, '\n');
    counts->tail_used = used;
}

static uint32_t count_unlisted_in_period(const posting_ask_run *run, int64_t from_utc, int64_t to_utc, size_t count) {
    uint32_t unlisted = 0;
    for (size_t idx = 0; idx < POSTS_CAP; idx++) {
        const posts_entry *entry = &run->facts.posts->entries[idx];
        if (entry->state != EDITORIAL_POST_DRAFT) continue;
        if (entry->event_start_utc < from_utc || entry->event_start_utc > to_utc) continue;
        if (!posting_request_has_post(run->scratch->pairs, count, entry->post_id)) unlisted += 1u;
    }
    return unlisted;
}

static void bump_count(uint16_t *slot) {
    size_t next = (size_t)*slot + 1u;
    (void)posting_values_narrow_u16(next, slot);
}

static uint8_t check_in_period(const posting_ask_run *run, const posting_request_pair *pair, editorial_approve_wanted *wanted) {
    uint32_t revision = 0;
    uint8_t reason = posting_ask_check_approve_one(run, pair, wanted, &revision);
    if (reason != POSTING_REASON_OK || run->scratch->approval.approve_again == 0) return reason;
    return POSTING_REASON_APPROVAL_REFUSED;
}

static void process_batch_item(const posting_ask_run *run, const posting_request_pair *pair,
                               const posting_request_period *period, posting_ask_batch_counts *counts) {
    const posts_entry *entry = posts_find(run->facts.posts, pair->post_id);
    editorial_approve_wanted wanted;
    uint8_t reason;
    if (entry == NULL) {
        reason = POSTING_REASON_POST_NOT_FOUND;
    } else if (entry->event_start_utc < period->from_utc || entry->event_start_utc > period->to_utc) {
        reason = POSTING_REASON_OUT_OF_PERIOD;
    } else {
        reason = check_in_period(run, pair, &wanted);
    }
    if (reason == POSTING_REASON_OK && posting_ask_emit_approve_wanted(run->out, &wanted)) {
        bump_count(&counts->approved);
    } else {
        if (counts->refused == 0) counts->first_reason = reason;
        bump_count(&counts->refused);
    }
    append_batch_line(run, counts, pair->post_id, reason);
}

static void emit_period_reply(const posting_ask_run *run, const posting_request_period *period,
                              const posting_ask_batch_counts *counts) {
    bool all_refused = counts->approved == 0 && counts->refused > 0;
    posting_ask_answer_spec spec = {
        .period_from_utc = period->from_utc,
        .period_to_utc = period->to_utc,
        .count = counts->approved,
        .refused_count = counts->refused,
        .outcome = all_refused ? POSTING_OUTCOME_REFUSED : POSTING_OUTCOME_OK,
        .audit_outcome = all_refused ? POSTING_AUDIT_REFUSED : POSTING_AUDIT_ALLOWED,
        .reason = counts->first_reason,
        .tail = run->scratch->answer_tail,
        .tail_bytes = counts->tail_used,
    };
    spec.revision = count_unlisted_in_period(run, period->from_utc, period->to_utc,
                                             (size_t)counts->approved + (size_t)counts->refused);
    posting_ask_emit_reply(run, &spec);
}

void posting_ask_do_approve_period(const posting_ask_run *run) {
    posting_request_period period = {0};
    uint8_t reason = POSTING_REASON_BAD_ARGS;
    posting_ask_batch_counts counts = {0};
    uint8_t outcome;
    if (!posting_request_read_period(run->reader, run->scratch->pairs, &period, &reason)) {
        outcome = reason == POSTING_REASON_TOO_MANY_PAIRS ? POSTING_OUTCOME_REFUSED : POSTING_OUTCOME_INVALID;
        posting_ask_refuse(run, NULL, outcome, reason);
        return;
    }
    for (size_t idx = 0; idx < period.count; idx++) {
        process_batch_item(run, &run->scratch->pairs[idx], &period, &counts);
    }
    emit_period_reply(run, &period, &counts);
}
