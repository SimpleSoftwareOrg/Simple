#include <string.h>

#include "lib/view/words/words.h"
#include "systems/posting/editorial/posting_sheets/src/posting_sheets_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum { CALL_SIGNS = 40, CALL_DAY_BYTES = 32, CALL_BEYOND_ASCII = 0x80, CALL_ROOM_BYTES = 256 };

static size_t mark_at(core_str_t text, size_t pos, const char *const *marks, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        const size_t bytes = strlen(marks[index]);
        if (text.len - pos >= bytes && memcmp(text.ptr + pos, marks[index], bytes) == 0) return bytes;
    }
    return 0u;
}

static size_t quote_bytes(core_str_t text, size_t pos) {
    static const char *const marks[] = {"\"", "\u201c", "\u201d", "\u201e", "\u201f", "\u00ab", "\u00bb", "\u2033", "\uff02"};
    return mark_at(text, pos, marks, sizeof marks / sizeof marks[0]);
}

static void put_without_quotes(posting_view_buf *buf, core_str_t text, const char *instead) {
    size_t pos = 0u;
    while (pos < text.len) {
        const size_t quote = quote_bytes(text, pos);
        if (quote > 0u) posting_view_buf_cstr(buf, instead);
        else posting_view_buf_plain(buf, text.ptr + pos, 1u);
        pos += quote > 0u ? quote : 1u;
    }
}

static size_t last_mark_bytes(core_str_t text) {
    static const char *const marks[] = {".", ",", ";", ":", "-", " ", "\u2026", "\u2013", "\u2014"};
    for (size_t bytes = 1u; bytes <= 3u && bytes < text.len; bytes += 2u) {
        const size_t found = mark_at(text, text.len - bytes, marks, sizeof marks / sizeof marks[0]);
        if (found == bytes) return bytes;
    }
    return 0u;
}

static core_str_t without_last_marks(core_str_t title) {
    core_str_t left = title;
    size_t bytes = last_mark_bytes(left);
    while (bytes > 0u) {
        left.len -= bytes;
        bytes = last_mark_bytes(left);
    }
    return left;
}

static core_str_t short_of(core_str_t title) {
    size_t signs = 0u;
    size_t word_end = 0u;
    size_t pos = 0u;
    while (pos < title.len) {
        if (((unsigned char)title.ptr[pos] & 0xC0u) != 0x80u) {
            if (title.ptr[pos] == ' ') word_end = pos;
            if (signs == CALL_SIGNS) break;
            signs += 1u;
        }
        pos += 1u;
    }
    if (pos < title.len && word_end > 0u) pos = word_end;
    return without_last_marks((core_str_t){title.ptr, pos});
}

static bool is_other_event_of_that_name(const posting_sheets_source *source, core_str_t name) {
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_EVENTS_CAP; slot++) {
        const posting_content_event *event = &source->content->events[slot];
        if (event->used == 0u || event->has_name == 0u || event->name_len != name.len) continue;
        if (memcmp(event->event_id, source->event_id, EDITORIAL_ID_BYTES) == 0) continue;
        if (memcmp(event->name, name.ptr, name.len) == 0) return true;
    }
    return false;
}

static bool begins_the_same(const posting_sheets_source *source, const posting_content_post *post, core_str_t called) {
    char room[POSTING_SHEETS_TITLE_BYTES];
    const posting_sheets_source other = {.content = source->content, .event_id = post->event_id, .text = {post->text, post->text_bytes}};
    return core_str_eq(short_of(posting_sheets_title(&other, (core_str_t){0}, room)), called);
}

static bool is_other_text_that_begins_so(const posting_sheets_source *source, const uint8_t *post_id, core_str_t called) {
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_POSTS_CAP; slot++) {
        const posting_content_post *post = &source->content->posts[slot];
        if (post->used == 0u || post->channel != source->channel || !posting_approval_has_no_event(post->event_id)) continue;
        if (memcmp(post->post_id, post_id, EDITORIAL_ID_BYTES) != 0 && begins_the_same(source, post, called)) return true;
    }
    return false;
}

static int64_t start_of(const posting_sheets_source *source) {
    const posting_content_event *event = source->event_id == NULL ? NULL : posting_lines_event(source->content, source->event_id);
    return event != NULL && event->has_core != 0u ? event->start_utc : source->start_utc;
}

static void put_day(posting_view_buf *buf, const posting_sheets_source *source) {
    const int64_t start_utc = start_of(source);
    char day[CALL_DAY_BYTES];
    if (start_utc <= 0) return;
    posting_view_buf_cstr(buf, " of ");
    posting_view_buf_plain(buf, day, words_day_text(words_shown_day(start_utc, source->base_offset_s), day, sizeof day));
}

static bool is_name_sign(unsigned char byte) {
    return (byte >= '0' && byte <= '9') || (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z');
}

static size_t mark_bytes(core_str_t text, size_t pos) {
    static const char *const marks[] = {"\u2013", "\u2014", "\u2026", "\u2018", "\u2019", "\u201a", "\u2022", "\u00b7"};
    if ((unsigned char)text.ptr[pos] < CALL_BEYOND_ASCII) return is_name_sign((unsigned char)text.ptr[pos]) ? 0u : 1u;
    return mark_at(text, pos, marks, sizeof marks / sizeof marks[0]);
}

static bool has_only_marks(core_str_t text) {
    size_t pos = 0u;
    while (pos < text.len) {
        const size_t quote = quote_bytes(text, pos);
        const size_t bytes = quote > 0u ? quote : mark_bytes(text, pos);
        if (bytes == 0u) return false;
        pos += bytes;
    }
    return true;
}

static bool needs_its_day(const posting_sheets_source *source, const posting_columns_item *item, core_str_t called) {
    if (source->content == NULL || source->event_id == NULL) return false;
    if (posting_sheets_has_a_name(source)) return is_other_event_of_that_name(source, item->title);
    return is_other_text_that_begins_so(source, item->post_id, called);
}

static void put_name(posting_view_buf *buf, core_str_t called, bool has_a_name) {
    posting_view_buf_cstr(buf, has_a_name ? " for " : " '");
    put_without_quotes(buf, called, has_a_name ? "'" : "");
    if (!has_a_name) posting_view_buf_cstr(buf, "'");
}

void posting_sheets_call(posting_view_buf *buf, const posting_columns_item *item, const posting_sheets_source *source) {
    const bool has_a_name = posting_sheets_has_a_name(source);
    char room[POSTING_SHEETS_TITLE_BYTES];
    const core_str_t title = posting_sheets_title(source, item->title, room);
    const core_str_t called = has_a_name ? title : short_of(title);
    const bool is_nameless = has_only_marks(called);
    if (!is_nameless) put_name(buf, called, has_a_name);
    if (is_nameless || needs_its_day(source, item, called)) put_day(buf, source);
    posting_view_buf_cstr(buf, " on ");
    put_without_quotes(buf, item->channel, "'");
}

static void put_call_words(rows *builder, uint8_t key, core_str_t text, const char *instead) {
    char room[CALL_ROOM_BYTES];
    posting_view_buf buf = {.data = room, .cap = sizeof room};
    put_without_quotes(&buf, text, instead);
    if (!buf.overflow) posting_sheets_put_words(builder, key, (core_str_t){room, buf.used});
}

void posting_sheets_put_call(rows *builder, const posting_columns_item *item, const posting_sheets_source *source) {
    const bool has_a_name = posting_sheets_has_a_name(source);
    char room[POSTING_SHEETS_TITLE_BYTES];
    const core_str_t title = posting_sheets_name(source, item->title, room);
    const core_str_t called = has_a_name ? title : short_of(title);
    const bool is_nameless = has_only_marks(called);
    const int64_t start_utc = is_nameless || needs_its_day(source, item, called) ? start_of(source) : 0;
    const char *by = has_a_name ? "event" : "text";
    rows_text(builder, POSTING_ROW_KEY_CALL_BY, core_str_from_cstr(is_nameless ? "day" : by));
    if (!is_nameless) put_call_words(builder, POSTING_ROW_KEY_CALL_NAME, called, has_a_name ? "'" : "");
    if (start_utc > 0) rows_signed(builder, POSTING_ROW_KEY_CALL_DAY, words_shown_day(start_utc, source->base_offset_s));
    put_call_words(builder, POSTING_ROW_KEY_CALL_CHANNEL, item->channel, "'");
}
