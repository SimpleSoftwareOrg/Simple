#include "systems/posting/editorial/posting_ask/src/posting_ask_internal.h"

static void posting_ask_missing_online(const posting_ask_run *run, posting_ask_unclear *item) {
    if (posting_ask_read_number(run, item, true) != RESOLVE_WORDS_NO_CLEAR) {
        posting_ask_why_no(run, item, RESOLVE_WORDS_NO_KNOWN, POSTING_REASON_BAD_ARGS);
        return;
    }
    if (!posting_ask_emit_online(run, item, item->record->live_utc, true)) return;
    resolve_words_missing_online(&item->buf, &item->words);
    posting_ask_answer_settled(run, item);
}

void posting_ask_settle_clear(const posting_ask_run *run, posting_ask_unclear *item, resolve_words_no clear_why) {
    const pub_marks_books books = {.marks = run->facts.marks, .follow = run->facts.follow, .pubs = run->facts.pubs};
    const uint8_t kind = item->words.is_withdrawn != 0u ? PUB_MARKS_WORD_STORED
                                                        : pub_marks_missing_kind(&books, item->record);
    const posting_request_outcome outcome = item->request.outcome;
    if (kind == PUB_MARKS_WORD_STORED) {
        posting_ask_why_no(run, item, clear_why, POSTING_REASON_BAD_TRANSITION);
        return;
    }
    if (kind != PUB_MARKS_WORD_GONE_SERVICE && outcome == POSTING_REQUEST_ONLINE) {
        posting_ask_missing_online(run, item);
        return;
    }
    if (resolve_words_missing_say(&item->buf, &item->words, kind == PUB_MARKS_WORD_GONE_SERVICE,
                                  outcome == POSTING_REQUEST_LOOK)) {
        posting_ask_answer_settled(run, item);
        return;
    }
    posting_ask_refuse_saying(run, item->record->post_id, POSTING_REASON_BAD_TRANSITION, &item->buf);
}
