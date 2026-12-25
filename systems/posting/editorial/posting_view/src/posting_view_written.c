#include "systems/posting/editorial/answer_words/answer_words.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/shared/posting_book/posting_book.h"

static bool is_by_a_person(const posts_entry *entry) {
    return entry->origin == EDITORIAL_ORIGIN_PERSON && entry->editor != 0;
}

static void put_moment(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_DRAFT) return;
    posting_view_buf_cstr(buf, " on ");
    approval_words_moment(buf, ctx->facts.content, posting_view_utc(entry->updated_us));
}

static bool is_online(const posting_view_ctx *ctx, const posts_entry *entry) {
    const posting_book_pub *online = posting_book_online(ctx->facts.content->pubs, entry->post_id);
    return online != NULL && online->revision == entry->revision;
}

void posting_view_put_written(posting_view_buf *buf, const posting_view_ctx *ctx, const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_DRAFT || !is_by_a_person(entry)) return;
    posting_view_buf_part_cstr(buf, POSTING_PART_WRITTEN, "written: ", "by person ");
    posting_view_buf_u64(buf, entry->editor);
    put_moment(buf, ctx, entry);
    posting_lines_put_row_end(buf);
}

void posting_view_put_replaced(posting_view_buf *buf, const posting_view_ctx *ctx) {
    const posts_entry *entry = posts_find(ctx->facts.posts, ctx->answer->post_id);
    core_str_t text;
    if (entry == NULL || entry->revision >= ctx->answer->revision || !is_by_a_person(entry) || is_online(ctx, entry)) return;
    text = posts_text_of(ctx->facts.posts, entry->post_id);
    if (text.len != entry->text_bytes || text.len == 0u) return;
    posting_view_buf_cstr(buf, "replaced: this new text takes the place of the one that person ");
    posting_view_buf_u64(buf, entry->editor);
    posting_view_buf_cstr(buf, " wrote");
    put_moment(buf, ctx, entry);
    posting_view_buf_cstr(buf, "\nold ");
    answer_words_text(buf, text, entry->text_bytes);
    posting_view_buf_raw(buf, "\n", 1u);
}
