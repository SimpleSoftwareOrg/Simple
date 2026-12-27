#include "systems/posting/editorial/resolve_words/resolve_words.h"

static void resolve_words_put_again_end(posting_view_buf *buf, core_str_t words) {
    if (words.len == 0u || words.ptr[words.len - 1u] != '.') {
        posting_view_buf_cstr(buf, ".");
    }
}

static void resolve_words_put_again_not(posting_view_buf *buf, const resolve_words_case *item) {
    const posting_when_promise *promise = item->promise;
    posting_view_buf_cstr(buf, "This post is planned once more for ");
    posting_when_put_channel(buf, &item->place);
    if (item->due.utc > item->now_utc) {
        posting_view_buf_cstr(buf, ": ");
        posting_when_put_time(buf, &item->due);
    }
    if (promise == NULL || promise->words.len == 0u || promise->words.ptr == NULL) {
        posting_view_buf_cstr(buf, ".");
        return;
    }
    posting_view_buf_cstr(buf, ", but as things stand it will not go out: ");
    posting_view_buf_plain(buf, promise->words.ptr, promise->words.len);
    resolve_words_put_again_end(buf, promise->words);
}

static void resolve_words_put_again_planned(posting_view_buf *buf, const resolve_words_case *item) {
    const posting_when_promise *promise = item->promise;
    posting_view_buf_cstr(buf, "This post is planned once more for ");
    posting_when_put_channel(buf, &item->place);
    if (item->due.utc > item->now_utc) {
        posting_view_buf_cstr(buf, ": ");
        posting_when_put_time(buf, &item->due);
    }
    if (promise != NULL && promise->words.len > 0u && promise->words.ptr != NULL) {
        posting_view_buf_cstr(buf, "; ");
        posting_view_buf_plain(buf, promise->words.ptr, promise->words.len);
        resolve_words_put_again_end(buf, promise->words);
        return;
    }
    posting_view_buf_cstr(buf, ".");
}

static void resolve_words_put_again_body(posting_view_buf *buf, const resolve_words_case *item) {
    const posting_when_promise *promise = item->promise;
    if (promise != NULL && promise->kind == POSTING_WHEN_PROMISE_NOT) {
        resolve_words_put_again_not(buf, item);
        return;
    }
    if (promise != NULL && (promise->kind != POSTING_WHEN_PROMISE_GOES || promise->is_later != 0u)) {
        resolve_words_put_again_planned(buf, item);
        return;
    }
    posting_view_buf_cstr(buf, "This post goes out once more on ");
    posting_when_put_channel(buf, &item->place);
    if (item->due.utc > item->now_utc) {
        posting_view_buf_cstr(buf, ": ");
        posting_when_put_time(buf, &item->due);
        posting_view_buf_cstr(buf, ".");
    } else {
        posting_view_buf_cstr(buf, ", at once if the channel is on.");
    }
}

void resolve_words_again(posting_view_buf *buf, const resolve_words_case *item) {
    size_t mark;
    if (buf == NULL || buf->overflow) return;
    mark = buf->used;
    resolve_words_put_again_body(buf, item);
    posting_view_buf_cstr(buf, " If the first message appears after all, delete one of them by hand. Call show to see how it went.");
    if (buf->overflow) buf->used = mark;
}
