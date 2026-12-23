#include "systems/posting/editorial/need_words/need_words.h"

static void put_picture_way(posting_view_buf *buf, const need_words_post *post) {
    if (post->state != EDITORIAL_POST_DRAFT) {
        posting_view_buf_cstr(buf, ". Withdraw it, add pictures with edit, then approve it again.");
    } else if (post->no_event != 0) {
        posting_view_buf_cstr(buf, ". Add pictures with edit, then approve it.");
    } else {
        posting_view_buf_cstr(buf, ". To do: ");
        posting_view_buf_cstr(buf, need_words_do(NEED_WORDS_PICTURE));
        posting_view_buf_cstr(buf, ".");
    }
}

void need_words_refuse_pictures(posting_view_buf *buf, const need_words_post *post, const posting_when_place *place) {
    posting_view_buf_cstr(buf, "Refused: this post has ");
    posting_view_buf_u64(buf, post->pictures);
    posting_view_buf_cstr(buf, post->pictures == 1u ? " picture, but " : " pictures, but ");
    posting_when_put_channel(buf, place);
    posting_view_buf_cstr(buf, " needs at least ");
    posting_view_buf_u64(buf, post->pictures_least);
    put_picture_way(buf, post);
}
