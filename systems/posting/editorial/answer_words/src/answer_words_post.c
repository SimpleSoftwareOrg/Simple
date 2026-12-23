#include "systems/posting/editorial/answer_words/answer_words.h"

void answer_words_images(posting_view_buf *buf, const char *names, uint8_t image_count) {
    uint8_t count = image_count <= EDITORIAL_IMAGES_MAX ? image_count : EDITORIAL_IMAGES_MAX;
    posting_view_buf_cstr(buf, "images: ");
    if (count == 0) { posting_view_buf_cstr(buf, "none\n"); return; }
    for (uint8_t idx = 0; idx < count; idx++) {
        const char *slot = names + (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES;
        size_t len = 0;
        while (len < EDITORIAL_IMAGE_NAME_BYTES && slot[len] != '\0') len += 1u;
        if (idx > 0) posting_view_buf_raw(buf, ",", 1u);
        posting_view_buf_plain(buf, slot, len);
    }
    posting_view_buf_raw(buf, "\n", 1u);
}

static const char *cut_reason_of(uint16_t bit) {
    if (bit < 7u) return " (over byte bound)";
    return bit == 7u ? " (over item or name bound)" : " (over limit or invalid url/variant)";
}

void answer_words_cuts(posting_view_buf *buf, uint16_t mask) {
    static const char *const names[9] = {
        "djs", "description_en", "description_bg", "short_description_en",
        "short_description_bg", "dress_code", "dress_code_bg", "tickets", "images"};
    bool first = true;
    posting_view_buf_cstr(buf, "cut: ");
    if (mask == 0) { posting_view_buf_cstr(buf, "none\n"); return; }
    for (uint16_t bit = 0; bit < 9u; bit++) {
        if (((mask >> bit) & 1u) == 0) continue;
        if (!first) posting_view_buf_cstr(buf, ", ");
        posting_view_buf_cstr(buf, names[bit]);
        posting_view_buf_cstr(buf, cut_reason_of(bit));
        first = false;
    }
    posting_view_buf_raw(buf, "\n", 1u);
}

static char show_text_byte(char stored) {
    unsigned char byte = (unsigned char)stored;
    if (byte == 0x0Au) return stored;
    if (byte < 0x20u || byte == 0x7Fu) return ' ';
    return stored;
}

void answer_words_text(posting_view_buf *buf, core_str_t text, uint32_t text_len) {
    if (text_len == 0 || text.ptr == NULL) {
        posting_view_buf_cstr(buf, "text: none\n");
        return;
    }
    posting_view_buf_cstr(buf, "text:\n");
    for (uint32_t idx = 0; idx < text_len; idx++) {
        char shown = show_text_byte(text.ptr[idx]);
        posting_view_buf_raw(buf, &shown, 1u);
    }
}

static const char *undrafted_reason(draft_form_status status) {
    if (status == DRAFT_FORM_NO_TIME) return "the venue's time zone is not set";
    if (status == DRAFT_FORM_TOO_LONG) return "its name and date do not fit the text limit";
    return "its form cannot be used";
}

void answer_words_no_draft(posting_view_buf *buf, uint8_t channel, const char lang[EDITORIAL_LANG_BYTES], draft_form_status status) {
    size_t mark = buf->used;
    if (buf->overflow) return;
    posting_view_buf_cstr(buf, "ch=");
    posting_view_buf_u64(buf, channel);
    posting_view_buf_cstr(buf, " lang=");
    posting_view_buf_plain(buf, lang, EDITORIAL_LANG_BYTES);
    posting_view_buf_cstr(buf, " post=none, no draft: ");
    posting_view_buf_cstr(buf, undrafted_reason(status));
    posting_view_buf_raw(buf, "\n", 1u);
    if (buf->overflow) buf->used = mark;
}

void answer_words_kept(posting_view_buf *buf, uint8_t stale_reason) {
    posting_view_buf_cstr(buf, "kept: a person edited this text. Since then ");
    posting_view_buf_cstr(buf, stale_reason == EDITORIAL_STALE_RULE_CHANGED
                                   ? "the form of the channel or the time zone"
                                   : "the event, a picture or a setting");
    posting_view_buf_cstr(buf, " changed. The text was not replaced, and it needs a new approval.\n"
                               "To take the new text, call edit with new_text. To keep the edited one, call edit with the text"
                               " at the end. Then approve.\n");
}

static void put_marked_lines(posting_view_buf *buf, core_str_t text) {
    posting_view_buf_cstr(buf, "new_text (without the \"| \" before each line):\n| ");
    for (size_t idx = 0; idx < text.len; idx++) {
        char shown = show_text_byte(text.ptr[idx]);
        posting_view_buf_raw(buf, &shown, 1u);
        if (shown == '\n') posting_view_buf_cstr(buf, "| ");
    }
    posting_view_buf_raw(buf, "\n", 1u);
}

void answer_words_new_text(posting_view_buf *buf, core_str_t text, size_t keep_free) {
    size_t mark = buf->used;
    size_t cap = buf->cap;
    if (buf->overflow) return;
    buf->cap = cap > keep_free ? cap - keep_free : 0u;
    if (buf->cap > mark) put_marked_lines(buf, text);
    buf->cap = cap;
    if (!buf->overflow && buf->used > mark) return;
    buf->used = mark;
    buf->overflow = false;
    posting_view_buf_cstr(buf, "new_text: too long to show beside this one.\n");
}

void answer_words_no_new_text(posting_view_buf *buf, draft_form_status status) {
    posting_view_buf_cstr(buf, "new_text: none, ");
    posting_view_buf_cstr(buf, undrafted_reason(status));
    posting_view_buf_raw(buf, "\n", 1u);
}

void answer_words_drafts_soon(posting_view_buf *buf, uint32_t count) {
    if (count == 0u) return;
    posting_view_buf_cstr(buf, "drafts_soon count=");
    posting_view_buf_u64(buf, count);
    posting_view_buf_cstr(buf, " action=none (written or written anew in the next seconds; then ask again)\n");
}

void answer_words_drafts_later(posting_view_buf *buf, uint32_t count) {
    if (count == 0u) return;
    posting_view_buf_cstr(buf, "drafts_later count=");
    posting_view_buf_u64(buf, count);
    posting_view_buf_cstr(buf, " action=none (events after the planning window; their drafts come by themselves)\n");
}
