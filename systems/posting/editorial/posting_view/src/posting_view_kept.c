#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

enum { POSTING_VIEW_KEPT_FREE = 128 };

static bool is_kept(const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_STALE_STATE || entry->origin != EDITORIAL_ORIGIN_PERSON) return false;
    return entry->reason == EDITORIAL_STALE_EVENT_CHANGED || entry->reason == EDITORIAL_STALE_RULE_CHANGED;
}

void posting_view_append_kept(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry, size_t text_len) {
    draft_form_aim aim = {.content = ctx->facts.content, .channel = entry->channel, .lang = {entry->lang[0], entry->lang[1]}};
    const drafting_event *event = drafting_event_find(ctx->facts.drafting, entry->event_id);
    draft_form_draft made;
    draft_form_status status;
    if (event == NULL || !is_kept(entry)) return;
    status = drafting_build(event, aim, &ctx->scratch->fresh, &made);
    answer_words_kept(buf, entry->reason);
    if (status == DRAFT_FORM_READY) {
        answer_words_new_text(buf, (core_str_t){ctx->scratch->fresh.text, made.text_bytes}, text_len + POSTING_VIEW_KEPT_FREE);
    } else {
        answer_words_no_new_text(buf, status);
    }
}
