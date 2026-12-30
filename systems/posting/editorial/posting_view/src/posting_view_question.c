#include "systems/posting/editorial/posting_view/posting_view_question.h"

#include <string.h>

#include "systems/posting/editorial/drafting_book/drafting_book.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"

_Static_assert((int)POSTING_VIEW_QUESTION_CHANNEL_BYTES == (int)POSTING_COLUMNS_CHANNEL_BYTES, "a channel's words fit");
_Static_assert((int)POSTING_VIEW_QUESTION_TEXT_MAX == (int)POSTING_COLUMNS_TEXT_MAX_BYTES, "one longest text");

typedef struct question_taker {
    posting_view_question_post *question;
} question_taker;

bool posting_view_question_is_whole(uint32_t unread, bool overflow) {
    const uint32_t passing = (uint32_t)POSTING_COLUMNS_UNREAD_PRICES | (uint32_t)POSTING_COLUMNS_UNREAD_DAY;
    return (unread & ~passing) == 0u && !overflow;
}

void posting_view_question_hex(const uint8_t *bytes, size_t count, char *dest) {
    posting_fields_format_hex(bytes, count, dest);
}

static void question_take_hash(core_str_t hash, posting_view_question_post *question) {
    if (hash.len != POSTING_COLUMNS_HASH_MAX_BYTES) return;
    if (posting_fields_parse_hex(hash, question->shown, sizeof question->shown)) question->shown_hex = hash;
}

static void question_take(const posting_page_show_source *source, const void *user) {
    const question_taker *taker = user;
    posting_view_question_post *question = taker->question;
    posting_columns_show show;
    posting_page_build_show(source->input, source->sheet, source->room, &show);
    question->rows = (core_str_t){.ptr = source->sheet->data, .len = source->sheet->used};
    question->text = show.text;
    question->can_approve = show.item.can_approve == 1u;
    question->is_whole = posting_view_question_is_whole(show.unread, source->sheet->overflow);
    question_take_hash(show.hash, question);
}

static void question_take_channel(const drafting_state *drafting, uint8_t channel, posting_view_question_post *question) {
    question->channel_number = channel;
    question->channel = posting_columns_channel_words(drafting_channel_name(drafting, channel), channel, question->channel_room,
                                                      sizeof question->channel_room);
}

bool posting_view_question_of(const posting_view_facts *facts, posting_view_scratch *scratch, core_str_t post,
                              posting_view_question_post *question) {
    const question_taker taker = {.question = question};
    const posting_view_show_ask ask = {.post_id = question->post_id, .visit = question_take, .user = &taker};
    const posts_entry *entry;
    memset(question, 0, sizeof *question);
    if (!posting_fields_parse_hex(post, question->post_id, sizeof question->post_id)) return false;
    entry = posts_find(facts->posts, question->post_id);
    if (entry == NULL) return false;
    question_take_channel(facts->drafting, entry->channel, question);
    return posting_view_visit_show(facts, scratch, &ask);
}
