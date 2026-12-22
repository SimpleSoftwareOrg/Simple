#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static const char *const APPROVE_NAMES[] = {"post_id", "content_hash"};
static const char *const PERIOD_NAMES[] = {"from_utc", "to_utc", "items"};
static const char *const PAIR_NAMES[] = {"post_id", "content_hash"};

static const args_keys APPROVE_KEYS = {.names = APPROVE_NAMES, .count = 2, .echo = ARGS_ECHO_NONE};
static const args_keys PERIOD_KEYS = {.names = PERIOD_NAMES, .count = 3, .echo = ARGS_ECHO_NONE};
static const args_keys PAIR_KEYS = {.names = PAIR_NAMES, .count = 2, .echo = ARGS_ECHO_NONE};

static const args_field POST_ID_FIELD = {.name = "post_id", .missing = "bad", .wrong = "bad"};
static const args_field HASH_FIELD = {.name = "content_hash", .missing = "bad", .wrong = "bad"};
static const args_field FROM_FIELD = {.name = "from_utc", .missing = "bad", .wrong = "bad",
                                      .low = INT64_MIN, .high = INT64_MAX};
static const args_field TO_FIELD = {.name = "to_utc", .missing = "bad", .wrong = "bad",
                                    .low = INT64_MIN, .high = INT64_MAX};
static const args_field ITEMS_FIELD = {.name = "items", .missing = "bad", .wrong = "bad"};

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

static uint8_t check_approve_via_posts(const posting_ask_run *run, const posting_ask_pair *pair,
                                       const posts_entry *entry, editorial_approve_wanted *wanted) {
    uint8_t has_used = 0u;
    uint16_t used = posting_ask_used_fields_of(&run->facts, entry, &has_used);
    posts_approve_req req = {.cut_mask = posting_ask_cut_mask_of(&run->facts, entry),
                             .used_fields = used, .has_used_fields = has_used,
                             .actor = POSTS_ACTOR_PERSON};
    editorial_post_approved fact;
    memcpy(req.fact.post_id, pair->post_id, EDITORIAL_ID_BYTES);
    req.fact.revision = entry->revision;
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

static uint8_t check_approval(const posting_ask_run *run, const posting_ask_pair *pair, const posts_entry *entry) {
    approval_words_post post = posting_ask_words_post(run, entry);
    return approval_words_check(&post, pair->content_hash, &run->scratch->approval);
}

uint8_t posting_ask_check_approve_one(const posting_ask_run *run, const posting_ask_pair *pair,
                                      editorial_approve_wanted *wanted, uint32_t *out_rev) {
    const posts_entry *entry = posts_find(run->facts.posts, pair->post_id);
    uint8_t least = 0u;
    uint8_t reason;
    if (entry == NULL) return POSTING_REASON_POST_NOT_FOUND;
    *out_rev = entry->revision;
    if (entry->state != EDITORIAL_POST_DRAFT) return POSTING_REASON_BAD_TRANSITION;
    reason = check_approval(run, pair, entry);
    if (reason != POSTING_REASON_OK) return reason;
    reason = check_approve_via_posts(run, pair, entry, wanted);
    if (reason != POSTING_REASON_OK) return reason;
    reason = check_rules_for_post(run, entry);
    if (reason != POSTING_REASON_OK) return reason;
    if (posting_ask_pictures_missing(&run->facts, entry, &least)) return POSTING_REASON_TOO_FEW_PICTURES;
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

static void finish_single_approve(const posting_ask_run *run, const posting_ask_pair *pair) {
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
    if (!posting_ask_emit_approve_wanted(run->out, &wanted)) return;
    spec = (posting_ask_answer_spec){.post_id = pair->post_id, .revision = rev,
                                     .outcome = POSTING_OUTCOME_OK, .audit_outcome = POSTING_AUDIT_ALLOWED};
    posting_ask_emit_reply(run, &spec);
}

void posting_ask_do_approve(const posting_ask_run *run) {
    core_str_t post_raw = {NULL, 0};
    core_str_t hash_raw = {NULL, 0};
    posting_ask_pair pair;
    if (!args_known(run->reader, &APPROVE_KEYS) || args_string(run->reader, &POST_ID_FIELD, &post_raw) != ARGS_GIVEN ||
        args_string(run->reader, &HASH_FIELD, &hash_raw) != ARGS_GIVEN ||
        !posting_fields_parse_hex(post_raw, pair.post_id, EDITORIAL_ID_BYTES) ||
        !posting_fields_parse_hex(hash_raw, pair.content_hash, EDITORIAL_HASH_BYTES)) {
        posting_ask_refuse(run, NULL, POSTING_OUTCOME_INVALID, POSTING_REASON_BAD_ARGS);
        return;
    }
    finish_single_approve(run, &pair);
}

static bool pair_seen_before(const posting_ask_pair *pairs, size_t count, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    for (size_t idx = 0; idx < count; idx++) {
        if (memcmp(pairs[idx].post_id, post_id, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

static bool parse_one_pair(const posting_ask_run *run, const json_value_t *item, size_t index) {
    core_str_t post_raw = {NULL, 0};
    core_str_t hash_raw = {NULL, 0};
    posting_ask_pair *dst = &run->scratch->pairs[index];
    if (json_type(item) != JSON_OBJECT || !args_known_in(run->reader, item, &PAIR_KEYS, (core_str_t){NULL, 0})) {
        return false;
    }
    if (!json_get_str(json_obj_get(item, core_str_from_cstr("post_id")), &post_raw) ||
        !json_get_str(json_obj_get(item, core_str_from_cstr("content_hash")), &hash_raw)) {
        return false;
    }
    if (!posting_fields_parse_hex(post_raw, dst->post_id, EDITORIAL_ID_BYTES) ||
        !posting_fields_parse_hex(hash_raw, dst->content_hash, EDITORIAL_HASH_BYTES)) {
        return false;
    }
    return !pair_seen_before(run->scratch->pairs, index, dst->post_id);
}

static bool parse_period_items(const posting_ask_run *run, size_t *out_count, uint8_t *out_reason) {
    const json_value_t *items = NULL;
    size_t count;
    if (args_presence(run->reader, &ITEMS_FIELD, &items) != ARGS_GIVEN || json_type(items) != JSON_ARRAY) {
        *out_reason = POSTING_REASON_BAD_ARGS;
        return false;
    }
    count = json_len(items);
    if (count > POSTING_APPROVE_PERIOD_MAX) { *out_reason = POSTING_REASON_TOO_MANY_PAIRS; return false; }
    for (size_t idx = 0; idx < count; idx++) {
        if (!parse_one_pair(run, json_at(items, idx), idx)) { *out_reason = POSTING_REASON_BAD_ARGS; return false; }
    }
    *out_count = count;
    return true;
}

typedef struct posting_ask_period_spec {
    int64_t from_utc;
    int64_t to_utc;
    size_t count;
} posting_ask_period_spec;

static bool parse_period_args(const posting_ask_run *run, posting_ask_period_spec *period, uint8_t *out_reason) {
    if (!args_known(run->reader, &PERIOD_KEYS) ||
        args_i64(run->reader, &FROM_FIELD, &period->from_utc) != ARGS_GIVEN ||
        args_i64(run->reader, &TO_FIELD, &period->to_utc) != ARGS_GIVEN ||
        period->to_utc < period->from_utc) {
        *out_reason = POSTING_REASON_BAD_PERIOD;
        return false;
    }
    return parse_period_items(run, &period->count, out_reason);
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
        if (!pair_seen_before(run->scratch->pairs, count, entry->post_id)) unlisted += 1u;
    }
    return unlisted;
}

static void bump_count(uint16_t *slot) {
    size_t next = (size_t)*slot + 1u;
    (void)posting_values_narrow_u16(next, slot);
}

static void process_batch_item(const posting_ask_run *run, const posting_ask_pair *pair,
                               const posting_ask_period_spec *period, posting_ask_batch_counts *counts) {
    const posts_entry *entry = posts_find(run->facts.posts, pair->post_id);
    editorial_approve_wanted wanted;
    uint32_t rev = 0;
    uint8_t reason;
    if (entry == NULL) {
        reason = POSTING_REASON_POST_NOT_FOUND;
    } else if (entry->event_start_utc < period->from_utc || entry->event_start_utc > period->to_utc) {
        reason = POSTING_REASON_OUT_OF_PERIOD;
    } else {
        reason = posting_ask_check_approve_one(run, pair, &wanted, &rev);
    }
    if (reason == POSTING_REASON_OK && posting_ask_emit_approve_wanted(run->out, &wanted)) {
        bump_count(&counts->approved);
    } else {
        if (counts->refused == 0) counts->first_reason = reason;
        bump_count(&counts->refused);
    }
    append_batch_line(run, counts, pair->post_id, reason);
}

static void emit_period_reply(const posting_ask_run *run, const posting_ask_period_spec *period,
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
    posting_ask_period_spec period = {0};
    uint8_t reason = POSTING_REASON_BAD_ARGS;
    posting_ask_batch_counts counts = {0};
    uint8_t outcome;
    if (!parse_period_args(run, &period, &reason)) {
        outcome = reason == POSTING_REASON_TOO_MANY_PAIRS ? POSTING_OUTCOME_REFUSED : POSTING_OUTCOME_INVALID;
        posting_ask_refuse(run, NULL, outcome, reason);
        return;
    }
    for (size_t idx = 0; idx < period.count; idx++) {
        process_batch_item(run, &run->scratch->pairs[idx], &period, &counts);
    }
    emit_period_reply(run, &period, &counts);
}
