#include "systems/posting/editorial/answer_words/answer_words.h"

#include "lib/base/core/parse.h"

enum { ANSWER_WORDS_CUT_TICKETS_BIT = 7 };

void answer_words_images(posting_view_buf *buf, const char *names, uint8_t image_count) {
    uint8_t count = image_count <= EDITORIAL_IMAGES_MAX ? image_count : EDITORIAL_IMAGES_MAX;
    posting_view_buf_part(buf, POSTING_PART_OTHER, "images: ");
    if (count == 0) { posting_view_buf_cstr(buf, "none"); posting_lines_put_row_end(buf); return; }
    for (uint8_t idx = 0; idx < count; idx++) {
        const char *slot = names + (size_t)idx * EDITORIAL_IMAGE_NAME_BYTES;
        size_t len = 0;
        while (len < EDITORIAL_IMAGE_NAME_BYTES && slot[len] != '\0') len += 1u;
        if (idx > 0) posting_view_buf_raw(buf, ",", 1u);
        posting_view_buf_plain(buf, slot, len);
    }
    posting_lines_put_row_end(buf);
}

static const char *cut_reason_of(uint16_t bit) {
    if (bit < ANSWER_WORDS_CUT_TICKETS_BIT) return " (over byte bound)";
    return bit == ANSWER_WORDS_CUT_TICKETS_BIT ? " (over item or name bound)" : " (over limit or invalid url/variant)";
}

void answer_words_cuts(posting_view_buf *buf, uint16_t mask) {
    static const char *const names[] = {
        "djs", "description_en", "description_bg", "short_description_en",
        "short_description_bg", "dress_code", "dress_code_bg", "tickets", "images"};
    bool first = true;
    posting_view_buf_part(buf, POSTING_PART_OTHER, "cut: ");
    if (mask == 0) { posting_view_buf_cstr(buf, "none"); posting_lines_put_row_end(buf); return; }
    for (uint16_t bit = 0; bit < sizeof names / sizeof names[0]; bit++) {
        if (((mask >> bit) & 1u) == 0) continue;
        if (!first) posting_view_buf_cstr(buf, ", ");
        posting_view_buf_cstr(buf, names[bit]);
        posting_view_buf_cstr(buf, cut_reason_of(bit));
        first = false;
    }
    posting_lines_put_row_end(buf);
}

static char show_text_byte(char stored) {
    unsigned char byte = (unsigned char)stored;
    if (byte == '\n') return stored;
    if (core_ascii_control(byte)) return ' ';
    return stored;
}

void answer_words_text(posting_view_buf *buf, core_str_t text, uint32_t text_len) {
    if (text_len == 0 || text.ptr == NULL) {
        posting_view_buf_part_cstr(buf, POSTING_PART_OTHER, "text: ", "none");
        posting_lines_put_row_end(buf);
        return;
    }
    posting_view_buf_part(buf, POSTING_PART_OTHER, "text:\n");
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

void answer_words_kept(posting_view_buf *buf) {
    posting_view_buf_part_cstr(buf, POSTING_PART_OTHER, "kept: ", "a person wrote this text, so it was not replaced. Changed since: ");
}

void answer_words_cause(posting_view_buf *buf, uint8_t stale_reason) {
    if (stale_reason == EDITORIAL_STALE_PERSON_EDITS) {
        posting_view_buf_cstr(buf, "a person writes a new text");
        return;
    }
    posting_view_buf_cstr(buf, stale_reason == EDITORIAL_STALE_RULE_CHANGED ? "the channel's form or the time zone"
                                                                             : "the event, a picture or a setting");
}

void answer_words_facts(posting_view_buf *buf, uint8_t changed, bool is_first) {
    static const struct answer_words_fact {
        uint8_t bit;
        const char *words;
    } facts[] = {{DRAFT_EVENT_CHANGED_CORE, "the start or the end"}, {DRAFT_EVENT_CHANGED_NAME, "the title"},
                 {DRAFT_EVENT_CHANGED_PAGE, "the page name"},         {DRAFT_EVENT_CHANGED_TEXTS, "the texts"},
                 {DRAFT_EVENT_CHANGED_PRICES, "the tickets"},         {DRAFT_EVENT_CHANGED_PICTURES, "the pictures"}};
    bool first = is_first;
    for (size_t index = 0; index < sizeof facts / sizeof facts[0]; index++) {
        if ((changed & facts[index].bit) == 0) continue;
        if (!first) posting_view_buf_cstr(buf, "; ");
        posting_view_buf_cstr(buf, facts[index].words);
        first = false;
    }
}

static void put_new_time_choice(posting_view_buf *buf, uint32_t places) {
    posting_view_buf_cstr(buf, " edited_text_new_time is their text with the new time (changed in ");
    posting_view_buf_u64(buf, places);
    posting_view_buf_cstr(buf, places == 1u ? " place);" : " places);");
}

void answer_words_choose(posting_view_buf *buf, const answer_words_choice *choice) {
    posting_view_buf_cstr(buf, "choose: ask the person for one text, call edit with it, then approve.");
    if (choice->places > 0) put_new_time_choice(buf, choice->places);
    posting_view_buf_cstr(buf, " new_text is written by Simple; text is theirs, unchanged.\n");
    if (choice->is_moved != 0 && choice->places == 0) {
        posting_view_buf_cstr(buf, "check: the edited text does not name the old start in numbers.\n");
    }
    if (choice->is_new_day != 0) {
        posting_view_buf_cstr(buf, "check: the day changed; look for weekdays and months written as words.\n");
    }
}

static void put_marked_lines(posting_view_buf *buf, core_str_t text) {
    posting_view_buf_cstr(buf, " (without the \"| \" before each line):\n| ");
    for (size_t idx = 0; idx < text.len; idx++) {
        char shown = show_text_byte(text.ptr[idx]);
        posting_view_buf_raw(buf, &shown, 1u);
        if (shown == '\n') posting_view_buf_cstr(buf, "| ");
    }
    posting_view_buf_raw(buf, "\n", 1u);
}

static void put_beside(posting_view_buf *buf, const char *label, core_str_t text, size_t keep_free) {
    size_t mark;
    size_t cap = buf->cap;
    posting_view_buf_part(buf, POSTING_PART_OTHER, label);
    if (buf->overflow) return;
    mark = buf->used;
    buf->cap = cap > keep_free ? cap - keep_free : 0u;
    if (buf->cap > mark) put_marked_lines(buf, text);
    buf->cap = cap;
    if (!buf->overflow && buf->used > mark) return;
    buf->used = mark;
    buf->overflow = false;
    posting_view_buf_cstr(buf, ": too long to show beside this one.\n");
}

void answer_words_new_text(posting_view_buf *buf, core_str_t text, size_t keep_free) {
    put_beside(buf, "new_text", text, keep_free);
}

void answer_words_new_time(posting_view_buf *buf, core_str_t text, size_t keep_free) {
    put_beside(buf, "edited_text_new_time", text, keep_free);
}

void answer_words_no_new_text(posting_view_buf *buf, draft_form_status status) {
    posting_view_buf_part_cstr(buf, POSTING_PART_OTHER, "new_text: ", "none, ");
    posting_view_buf_cstr(buf, undrafted_reason(status));
    posting_lines_put_row_end(buf);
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
