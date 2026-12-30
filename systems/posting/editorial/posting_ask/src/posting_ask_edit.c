#include <string.h>

#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static void emit_edit_request(const posting_ask_run *run, const posting_request_edit *input) {
    if (input->given_inline) {
        posting_ask_finish_edit(run, &input->event, input->text.len > 0 ? input->text.ptr : "");
        return;
    }
    posting_ask_emit_edit_blob(run->out, &input->event);
}

static bool edit_is_refused(const posting_ask_run *run, const posts_entry *entry) {
    posting_view_buf words = {.data = run->scratch->answer_tail, .cap = sizeof run->scratch->answer_tail};
    const correct_words_case item = posting_ask_correction_of(&run->facts, entry);
    if (correct_words_edit_is_open(&item)) return false;
    if (!(schedule_choice_all_days_quiet(run->facts.rules, run->facts.content, entry, run->now_us / CORE_MICROS_PER_SECOND) &&
          item.message == CORRECT_WORDS_NO_MESSAGE && item.typed.len == 0u &&
          approval_words_closed_for_edit_quiet(&words, &item.post, true))) correct_words_why_not(&words, &item);
    if (words.used == 0u) posting_ask_refuse(run, entry->post_id, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_TRANSITION);
    else posting_ask_refuse_saying(run, entry->post_id, POSTING_REASON_BAD_TRANSITION, &words);
    return true;
}

static bool edit_has_to_wait(const posting_ask_run *run, const posts_entry *entry) {
    const bool is_draftable = correct_words_is_draftable(entry->state);
    if (posting_ask_refuse_unclear(run, entry->post_id)) return true;
    if (is_draftable && posting_ask_refuse_lost_deletion(run, entry->post_id)) return true;
    return (!is_draftable && posting_ask_refuse_lost_change(run, entry->post_id)) || edit_is_refused(run, entry);
}

__attribute__((noinline)) static void submit_edit_target(const posting_ask_run *run, posting_request_edit *input) {
    editorial_posting_edit_blob *event = &input->event;
    const posts_entry *entry = posts_find(run->facts.posts, event->post_id);
    if (entry == NULL) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_NOT_FOUND, POSTING_REASON_POST_NOT_FOUND);
        return;
    }
    if (posting_ask_refuse_out_of_reach(run, entry, "Not changed: ") || edit_has_to_wait(run, entry)) return;
    if (posting_ask_names_refused(run, entry, input)) return;
    if (entry->revision == UINT32_MAX) {
        posting_ask_refuse(run, event->post_id, POSTING_OUTCOME_REFUSED, POSTING_REASON_BAD_RULE);
        return;
    }
    event->revision = entry->revision + 1u;
    emit_edit_request(run, input);
}

void posting_ask_do_edit(const posting_ask_run *run) {
    posting_request_edit input;
    uint8_t reason = POSTING_REASON_BAD_ARGS;
    uint8_t outcome;
    memset(&input, 0, sizeof input);
    input.event.call = *run->call;
    if (!posting_request_read_edit(run->reader, &input, &reason)) {
        outcome = reason == POSTING_REASON_BAD_ARGS ? POSTING_OUTCOME_INVALID : POSTING_OUTCOME_REFUSED;
        posting_ask_refuse(run, NULL, outcome, reason);
        return;
    }
    submit_edit_target(run, &input);
}
