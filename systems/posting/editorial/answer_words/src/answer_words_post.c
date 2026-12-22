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
