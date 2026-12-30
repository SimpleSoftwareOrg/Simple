#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/kept_words/kept_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"

enum { POSTING_VIEW_KEPT_FREE = 128 };

static void put_system_text(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry, size_t keep_free) {
    draft_form_aim aim = {.content = ctx->facts.content, .channel = entry->channel, .lang = {entry->lang[0], entry->lang[1]}};
    const drafting_event *event = drafting_event_find(ctx->facts.drafting, entry->event_id);
    draft_form_draft made;
    draft_form_status status = drafting_build(event, aim, &ctx->scratch->fresh, &made);
    if (status == DRAFT_FORM_READY) {
        answer_words_new_text(buf, (core_str_t){ctx->scratch->fresh.text, made.text_bytes}, keep_free);
    } else {
        answer_words_no_new_text(buf, status);
    }
}

void posting_view_append_kept(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry, core_str_t text) {
    const post_known_books books = posting_facts_books(&ctx->facts);
    const drafting_event *event = drafting_event_find(ctx->facts.drafting, entry->event_id);
    const drafting_post *post = drafting_post_find(ctx->facts.drafting, entry->post_id);
    kept_words_case kept = {.content = ctx->facts.content, .text = text, .stale_reason = entry->reason,
                            .room = ctx->scratch->fresh.text, .room_cap = sizeof ctx->scratch->fresh.text,
                            .keep_free = text.len + POSTING_VIEW_KEPT_FREE, .start_before = entry->event_start_utc};
    if (event == NULL || !post_known_is_kept(&books, entry)) return;
    kept.start_after = event->has_core != 0 ? event->core.start_utc : kept.start_before;
    kept.changed = post != NULL ? post->changed : 0u;
    kept_words_put(buf, &kept);
    put_system_text(buf, ctx, entry, kept.keep_free);
}
