#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/edit_fact/edit_fact.h"
#include "systems/posting/editorial/posting_answer_lines/posting_answer_lines.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static uint8_t check_rules_for_post(const posting_ask_facts *facts, posting_ask_refuse_room *room, const posts_entry *entry) {
    core_str_t text = posts_text_of(facts->posts, entry->post_id);
    const publications_channel *channel = publications_channel_of(facts->pubs, entry->channel);
    rules_post_text_req req = {.bytes = (const uint8_t *)text.ptr, .length = text.len, .channel = entry->channel};
    rules_check_post_text(facts->rules, &req, &room->text_answer);
    if (room->text_answer.allowed != 1u) return rules_posting_reason(room->text_answer.reason);
    return posting_answer_lines_text_too_long(facts->content, entry, text, channel == NULL ? 0u : channel->mode)
               ? POSTING_REASON_TOO_LONG : POSTING_REASON_OK;
}

static uint8_t check_approve_via_posts(const posting_ask_facts *facts, posting_ask_refuse_room *room,
                                       const posts_entry *entry, uint32_t person) {
    uint8_t has_used = 0u;
    const edit_fact_sources sources = {.drafting = facts->drafting, .content = facts->content};
    uint16_t used = edit_fact_used_fields(&sources, entry, &has_used);
    posts_approve_req req = {.cut_mask = drafting_known_cut_mask(drafting_event_find(facts->drafting, entry->event_id), entry->lang),
                             .used_fields = used, .has_used_fields = has_used,
                             .actor = POSTS_ACTOR_PERSON, .again = room->approval.approve_again};
    editorial_post_approved fact;
    memcpy(req.fact.post_id, entry->post_id, EDITORIAL_ID_BYTES);
    req.fact.revision = entry->revision + req.again;
    req.fact.person = person;
    memcpy(req.fact.content_hash, room->approval.hash, EDITORIAL_HASH_BYTES);
    if (posts_approve(facts->posts, &req, &fact, &room->rejected)) {
        edit_fact_approval(&room->wanted, &fact);
        return POSTING_REASON_OK;
    }
    if (room->rejected.reason == EDITORIAL_REJECTED_BAD_RULE) return POSTING_REASON_STALE_HASH;
    return room->rejected.reason;
}

static uint8_t check_desk_for_post(const posting_ask_facts *facts, posting_ask_refuse_room *room,
                                   const posts_entry *entry) {
    const publications_channel *channel = publications_channel_of(facts->pubs, entry->channel);
    publications_desk_sources sources;
    if (channel == NULL || channel->mode != EDITORIAL_MODE_DESK) return POSTING_REASON_OK;
    sources = (publications_desk_sources){.posts = facts->posts, .drafting = facts->drafting,
                                          .rules = facts->rules, .work = room->desk_work,
                                          .work_cap = POSTING_DESK_JSON_TEXT_MAX,
                                          .tickets = room->desk_tickets};
    if (!publications_check_desk_post(&sources, entry->post_id, &room->desk_result, NULL)) return POSTING_REASON_OK;
    if (room->desk_result.status == POSTING_DESK_JSON_UNTYPEABLE) return POSTING_REASON_DESK_UNTYPEABLE;
    if (room->desk_result.status == POSTING_DESK_JSON_TOO_LONG) return POSTING_REASON_DESK_TOO_LONG;
    return POSTING_REASON_OK;
}

static uint8_t check_draft(const posting_ask_facts *facts, posting_ask_refuse_room *room,
                           const posts_entry *entry, uint32_t person) {
    if (posting_ask_correction_lost_of(facts, &room->approval, entry)) return POSTING_REASON_APPROVAL_REFUSED;
    if (drafting_is_behind(facts->drafting, facts->content, entry->post_id)) return POSTING_REASON_DRAFT_BEHIND;
    return check_approve_via_posts(facts, room, entry, person);
}

static uint8_t posting_ask_gates_with(const posting_ask_facts *facts, posting_ask_refuse_room *room,
                                      const posts_entry *entry, uint32_t person) {
    uint8_t least = 0u;
    uint8_t reason = check_draft(facts, room, entry, person);
    if (reason != POSTING_REASON_OK) return reason;
    reason = check_rules_for_post(facts, room, entry);
    if (reason != POSTING_REASON_OK) return reason;
    if (room->approval.edits_live == 0 && need_words_pictures_missing(facts->content, entry, &least)) return POSTING_REASON_TOO_FEW_PICTURES;
    return check_desk_for_post(facts, room, entry);
}

bool posting_ask_refuses(const posting_ask_facts *facts, posting_ask_refuse_room *room, const posts_entry *entry) {
    const approval_words_post post = posting_ask_words_post_of(facts, entry);
    uint8_t hash[EDITORIAL_HASH_BYTES];
    if (!approval_words_may_approve(&post, &room->approval)) return true;
    return posting_ask_gates_with(facts, room, entry, 1u) != POSTING_REASON_OK ||
           !approval_words_sheet_hash(&post, &room->approval, hash);
}

uint8_t posting_ask_gates(const posting_ask_run *run, const posts_entry *entry) {
    return posting_ask_gates_with(&run->facts, &run->scratch->gate, entry, run->call->ticket.person);
}

uint8_t posting_ask_check_pair(const posting_ask_run *run, const posting_request_pair *pair) {
    const posts_entry *entry = posts_find(run->facts.posts, pair->post_id);
    const approval_words_post *post;
    if (entry == NULL) return POSTING_REASON_POST_NOT_FOUND;
    post = &posting_ask_judge(run, entry)->post;
    if (post->will.kind == APPROVAL_WORDS_NOT_ASKED) {
        return approval_words_is_being_sent(run->facts.content, entry->post_id, entry->state, entry->revision)
                   ? POSTING_REASON_APPROVAL_REFUSED : POSTING_REASON_BAD_TRANSITION;
    }
    if (post->will.kind == APPROVAL_WORDS_CANNOT) return post->will.why;
    return approval_words_sheet_why(post, &run->scratch->gate.approval, pair->content_hash);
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
    if (run->scratch->gate.approval.approve_again != 0 && !draft_again(run, run->scratch->gate.wanted.post_id)) return false;
    return posting_ask_emit_approve_wanted(run->out, &run->scratch->gate.wanted);
}

answer_words_refusal posting_ask_refused_text(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t reason) {
    const rules_text_answer *found = &run->scratch->gate.text_answer;
    const bool is_of_this = found->allowed == 0u && rules_posting_reason(found->reason) == reason;
    return (answer_words_refusal){.text = posts_text_of(run->facts.posts, post_id), .match_offset = found->match_offset,
                                  .match_len = found->match_len, .reason = reason, .mismatch = is_of_this ? 0u : 1u};
}

static bool posting_ask_refuse_text(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t reason) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    const answer_words_refusal refusal = posting_ask_refused_text(run, post_id, reason);
    posting_answer_lines_put_text_refusal(&words, run->facts.content, posts_find(run->facts.posts, post_id), &refusal);
    posting_ask_refuse_saying(run, post_id, reason, &words);
    return true;
}

static bool posting_ask_refuse_sheet(const posting_ask_run *run, const posting_request_pair *pair, uint8_t reason) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    if (reason == POSTING_REASON_PLACE_CHANGED) {
        const posts_entry *entry = posts_find(run->facts.posts, pair->post_id);
        posting_lines_moved moved;
        if (entry == NULL) return true;
        moved = approval_words_sheet_moved(&posting_ask_judge(run, entry)->post, &run->scratch->gate.approval, pair->content_hash);
        approval_words_refuse_place(&words, &moved, drafting_channel_name(run->facts.drafting, entry->channel));
        posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_PLACE_CHANGED, &words);
        return true;
    }
    if (reason != POSTING_REASON_DAY_CHANGED) return false;
    const posting_when_moment then = schedule_choice_day(approval_words_sheet_day(pair->content_hash));
    approval_words_refuse_day(&words, &run->scratch->after.due, &then);
    posting_ask_refuse_saying(run, pair->post_id, POSTING_REASON_DAY_CHANGED, &words);
    return true;
}

static bool refuse_in_words(const posting_ask_run *run, const posting_request_pair *pair, uint8_t reason) {
    static const approval_words_case refused = {.lead = "Not approved: "};
    if (reason == POSTING_REASON_APPROVAL_REFUSED) {
        return posting_ask_say_approval(run, posts_find(run->facts.posts, pair->post_id), &refused);
    }
    if (reason == POSTING_REASON_DESK_UNTYPEABLE) {
        const posting_ask_answer_spec desk = answer_fact_desk(pair->post_id, &run->scratch->gate.desk_result);
        posting_ask_emit_reply(run, &desk);
        return true;
    }
    if (posting_answer_lines_is_text_reason(reason)) return posting_ask_refuse_text(run, pair->post_id, reason);
    if (reason == POSTING_REASON_TOO_FEW_PICTURES) posting_ask_refuse_pictures(run, pair->post_id);
    else return posting_ask_refuse_sheet(run, pair, reason);
    return true;
}

static void finish_single_approve(const posting_ask_run *run, const posting_request_pair *pair) {
    const uint8_t reason = posting_ask_check_pair(run, pair);
    const uint8_t outcome = reason == POSTING_REASON_POST_NOT_FOUND ? POSTING_OUTCOME_NOT_FOUND : POSTING_OUTCOME_REFUSED;
    posting_ask_answer_spec spec;
    if (refuse_in_words(run, pair, reason)) return;
    if (reason != POSTING_REASON_OK) { posting_ask_refuse(run, pair->post_id, outcome, reason); return; }
    if (!emit_approval(run)) return;
    spec = (posting_ask_answer_spec){.post_id = pair->post_id, .revision = run->scratch->gate.wanted.revision,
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
