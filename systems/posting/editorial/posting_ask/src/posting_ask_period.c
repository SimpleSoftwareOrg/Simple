#include <string.h>

#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static void posting_ask_fill_text_quote(const posting_ask_run *run, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                        answer_words_item *item) {
    const rules_text_answer *found = &run->scratch->text_answer;
    answer_words_refusal refusal = {.text = posts_text_of(run->facts.posts, post_id), .match_offset = found->match_offset,
                                    .match_len = found->match_len, .reason = item->reason,
                                    .mismatch = (found->allowed == 0u && rules_posting_reason(found->reason) == item->reason) ? 0u : 1u};
    item->quote = (core_str_t){run->scratch->note_buf,
                               answer_words_quote(&refusal, run->scratch->note_buf, sizeof run->scratch->note_buf)};
}

static void append_refused(const posting_ask_run *run, posting_ask_batch_counts *counts,
                           const posting_request_pair *pair, uint8_t reason) {
    const posting_desk_json_result *desk = &run->scratch->desk_result;
    const posts_entry *entry = posts_find(run->facts.posts, pair->post_id);
    answer_words_item item = {.post_id = pair->post_id, .reason = reason};
    uint8_t least = 0u;
    (void)posting_ask_check_pair(run, pair);
    if (reason == POSTING_REASON_DESK_UNTYPEABLE) {
        item.count = desk->untypeable_count;
        item.field = desk->first_field != NULL ? desk->first_field : "unknown";
    }
    if (reason == POSTING_REASON_TOO_FEW_PICTURES && entry != NULL && need_words_pictures_missing(run->facts.content, entry, &least)) {
        item.count = entry->image_count;
        item.least = least;
    }
    if (reason == POSTING_REASON_PLACE_CHANGED && entry != NULL) item.moved = posting_ask_moved(run, entry, pair->content_hash);
    if (entry != NULL) posting_ask_fill_text_quote(run, pair->post_id, &item);
    answer_words_put_item(run->scratch->answer_tail, &counts->tail_used, &item);
}

static void bump_count(uint16_t *slot) {
    size_t next = (size_t)*slot + 1u;
    (void)posting_values_narrow_u16(next, slot);
}

static uint8_t check_in_period(const posting_ask_run *run, const posting_request_period *period, size_t index, week_batch_turns *asked) {
    const posting_request_pair *pair = &run->scratch->pairs[index];
    const uint8_t reason = posting_ask_check_pair(run, pair);
    week_batch_turn turn = {.wanted_utc = INT64_MAX, .shown_day = approval_words_sheet_day(pair->content_hash)};
    if (reason == POSTING_REASON_POST_NOT_FOUND) return reason;
    if (!posting_request_in_period(period, run->scratch->after.post.event_start_utc)) return POSTING_REASON_OUT_OF_PERIOD;
    if (reason != POSTING_REASON_OK && reason != POSTING_REASON_DAY_CHANGED) return reason;
    if (run->scratch->approval.approve_again != 0) return POSTING_REASON_APPROVAL_REFUSED;
    if (run->scratch->after.post.will.kind == APPROVAL_WORDS_GOES_OUT) {
        turn.has_time = 1u;
        if (run->scratch->after.due.utc != 0) turn.wanted_utc = run->scratch->after.due.utc;
    }
    memcpy(turn.post_id, pair->post_id, EDITORIAL_ID_BYTES);
    (void)posting_values_narrow_u8(index, &turn.listed);
    asked->turns[asked->count] = turn;
    asked->count += 1u;
    return POSTING_REASON_OK;
}

static void approve_turn(const posting_ask_run *run, const week_batch_turn *turn, posting_ask_batch_counts *counts) {
    const posting_request_pair *pair = &run->scratch->pairs[turn->listed];
    const answer_words_item item = {.post_id = pair->post_id, .shown_day = turn->shown_day,
                                    .is_moved = turn->has_time != 0 ? turn->is_moved : 0u};
    (void)posting_ask_check_pair(run, pair);
    if (!posting_ask_emit_approve_wanted(run->out, &run->scratch->wanted)) return;
    bump_count(&counts->approved);
    answer_words_put_item(run->scratch->answer_tail, &counts->tail_used, &item);
}

static void take_turns(const posting_ask_run *run, week_batch_turns *asked, posting_ask_batch_counts *counts) {
    const week_batch_query query = {.posts = run->facts.posts, .rules = run->facts.rules, .batch = run->facts.week_batch,
                                    .content = run->facts.content};
    const week_batch_approvals approvals = {.room = &run->scratch->when_room, .now_us = run->now_us};
    week_batch_take_turns(&query, &approvals, asked);
    for (uint32_t index = 0; index < asked->count; index++) {
        const week_batch_turn *turn = &asked->turns[index];
        if (turn->out == WEEK_BATCH_OUT_NOT) approve_turn(run, turn, counts);
        else run->scratch->reasons[turn->listed] = turn->out == WEEK_BATCH_OUT_SOONER ? POSTING_REASON_SOONER : POSTING_REASON_NO_TIME_LATER;
    }
}

static void refuse_rest(const posting_ask_run *run, size_t count, posting_ask_batch_counts *counts) {
    for (size_t index = 0; index < count; index++) {
        const uint8_t reason = run->scratch->reasons[index];
        if (reason == POSTING_REASON_OK) continue;
        if (counts->refused == 0) counts->first_reason = reason;
        bump_count(&counts->refused);
        append_refused(run, counts, &run->scratch->pairs[index], reason);
    }
}

static void emit_period_reply(const posting_ask_run *run, const posting_request_period *period,
                              const posting_ask_batch_counts *counts) {
    posting_ask_answer_spec spec = answer_fact_period(period->from_utc, period->to_utc, counts, run->scratch->answer_tail);
    spec.revision = posting_request_unlisted(run->facts.posts, run->scratch->pairs, period,
                                             (size_t)counts->approved + (size_t)counts->refused);
    posting_ask_emit_reply(run, &spec);
}

void posting_ask_do_approve_period(const posting_ask_run *run) {
    posting_request_period period = {0};
    uint8_t reason = POSTING_REASON_BAD_ARGS;
    posting_ask_batch_counts counts = {0};
    week_batch_turns asked;
    uint8_t outcome;
    if (!posting_request_read_period(run->reader, run->scratch->pairs, &period, &reason)) {
        outcome = reason == POSTING_REASON_TOO_MANY_PAIRS ? POSTING_OUTCOME_REFUSED : POSTING_OUTCOME_INVALID;
        posting_ask_refuse(run, NULL, outcome, reason);
        return;
    }
    asked = (week_batch_turns){.turns = run->scratch->turns, .post_ids = run->scratch->turn_ids};
    for (size_t idx = 0; idx < period.count; idx++) {
        run->scratch->reasons[idx] = check_in_period(run, &period, idx, &asked);
    }
    take_turns(run, &asked, &counts);
    refuse_rest(run, period.count, &counts);
    emit_period_reply(run, &period, &counts);
}
