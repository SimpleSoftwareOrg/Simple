#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/edit_fact/edit_fact.h"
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
    return rules_posting_reason(run->scratch->text_answer.reason);
}

static uint8_t check_approve_via_posts(const posting_ask_run *run, const posts_entry *entry) {
    uint8_t has_used = 0u;
    const edit_fact_sources sources = {.drafting = run->facts.drafting, .content = run->facts.content};
    uint16_t used = edit_fact_used_fields(&sources, entry, &has_used);
    posts_approve_req req = {.cut_mask = drafting_known_cut_mask(drafting_event_find(run->facts.drafting, entry->event_id), entry->lang),
                             .used_fields = used, .has_used_fields = has_used,
                             .actor = POSTS_ACTOR_PERSON, .again = run->scratch->approval.approve_again};
    editorial_post_approved fact;
    memcpy(req.fact.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    req.fact.revision = entry->revision + req.again;
    req.fact.person = run->call->ticket.person;
    memcpy(req.fact.content_hash, run->scratch->approval.hash, EDITORIAL_HASH_BYTES);
    if (posts_approve(run->facts.posts, &req, &fact, &run->scratch->rejected)) {
        edit_fact_approval(&run->scratch->wanted, &fact);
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

static uint8_t check_draft(const posting_ask_run *run, const posts_entry *entry) {
    if (posting_ask_correction_is_lost(run, entry)) return POSTING_REASON_APPROVAL_REFUSED;
    if (drafting_is_behind(run->facts.drafting, run->facts.content, entry->post_id)) return POSTING_REASON_DRAFT_BEHIND;
    return check_approve_via_posts(run, entry);
}

uint8_t posting_ask_gates(const posting_ask_run *run, const posts_entry *entry) {
    uint8_t least = 0u;
    uint8_t reason = check_draft(run, entry);
    if (reason != POSTING_REASON_OK) return reason;
    reason = check_rules_for_post(run, entry);
    if (reason != POSTING_REASON_OK) return reason;
    if (run->scratch->approval.edits_live == 0 && need_words_pictures_missing(run->facts.content, entry, &least)) return POSTING_REASON_TOO_FEW_PICTURES;
    return check_desk_for_post(run, entry);
}

uint8_t posting_ask_check_pair(const posting_ask_run *run, const posting_request_pair *pair) {
    const posts_entry *entry = posts_find(run->facts.posts, pair->post_id);
    const approval_words_post *post;
    if (entry == NULL) return POSTING_REASON_POST_NOT_FOUND;
    post = &posting_ask_judge(run, entry)->post;
    if (post->will.kind == APPROVAL_WORDS_NOT_ASKED) {
        return posting_ask_is_being_sent(run, entry) ? POSTING_REASON_APPROVAL_REFUSED : POSTING_REASON_BAD_TRANSITION;
    }
    if (post->will.kind == APPROVAL_WORDS_CANNOT) return post->will.why;
    return approval_words_sheet_why(post, &run->scratch->approval, pair->content_hash);
}

static bool draft_again(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES]) {
    const posts_entry *entry = posts_find(run->facts.posts, post_id);
    core_str_t text = posts_text_of(run->facts.posts, post_id);
    editorial_post_drafted *draft = &run->scratch->draft_fact;
    editorial_draft_wanted wanted;
    unsigned char *tail;
    if (entry == NULL) return false;
    edit_fact_again(draft, entry, run->call->ticket.person);
    edit_fact_pack(&wanted, draft);
    tail = posting_ask_emit_edit_wanted(run->out, &wanted, draft->text_bytes);
    if (tail == NULL) return false;
    if (text.len > 0) memcpy(tail, text.ptr, text.len);
    ev_commit(run->out);
    return true;
}

static bool emit_approval(const posting_ask_run *run) {
    if (run->scratch->approval.approve_again != 0 && !draft_again(run, run->scratch->wanted.post_id)) return false;
    return posting_ask_emit_approve_wanted(run->out, &run->scratch->wanted);
}

static bool posting_ask_refuse_text(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t reason) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    const rules_text_answer *found = &run->scratch->text_answer;
    answer_words_refusal refusal = {.text = posts_text_of(run->facts.posts, post_id), .match_offset = found->match_offset,
                                    .match_len = found->match_len, .reason = reason,
                                    .mismatch = (found->allowed == 0u && rules_posting_reason(found->reason) == reason) ? 0u : 1u};
    answer_words_text_refusal(&words, &refusal);
    posting_ask_refuse_saying(run, post_id, reason, &words);
    return true;
}

static bool refuse_in_words(const posting_ask_run *run, const posting_request_pair *pair, uint8_t reason) {
    posting_ask_answer_spec desk;
    if (reason == POSTING_REASON_APPROVAL_REFUSED) return posting_ask_say_approval(run, posts_find(run->facts.posts, pair->post_id), "Not approved: ");
    if (reason == POSTING_REASON_DESK_UNTYPEABLE) desk = answer_fact_desk(pair->post_id, &run->scratch->desk_result);
    if (reason == POSTING_REASON_DESK_UNTYPEABLE) posting_ask_emit_reply(run, &desk);
    else if (reason == POSTING_REASON_RESTRICTED_TERM || reason == POSTING_REASON_FORBIDDEN_PRICE) return posting_ask_refuse_text(run, pair->post_id, reason);
    else if (reason == POSTING_REASON_TOO_FEW_PICTURES) posting_ask_refuse_pictures(run, pair->post_id);
    else if (reason == POSTING_REASON_PLACE_CHANGED) posting_ask_refuse_place(run, pair);
    else if (reason == POSTING_REASON_DAY_CHANGED) posting_ask_refuse_day(run, pair);
    else return false;
    return true;
}

static void finish_single_approve(const posting_ask_run *run, const posting_request_pair *pair) {
    const uint8_t reason = posting_ask_check_pair(run, pair);
    const uint8_t outcome = reason == POSTING_REASON_POST_NOT_FOUND ? POSTING_OUTCOME_NOT_FOUND : POSTING_OUTCOME_REFUSED;
    posting_ask_answer_spec spec;
    if (refuse_in_words(run, pair, reason)) return;
    if (reason != POSTING_REASON_OK) { posting_ask_refuse(run, pair->post_id, outcome, reason); return; }
    if (!emit_approval(run)) return;
    spec = (posting_ask_answer_spec){.post_id = pair->post_id, .revision = run->scratch->wanted.revision,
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
