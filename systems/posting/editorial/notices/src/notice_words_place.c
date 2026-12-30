#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/notices/notice_words.h"
#include "systems/posting/editorial/posting_when/posting_when.h"

static const char title_joiner[] = "\xE2\x80\x8D";

static const posting_content_event *event_of(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    return entry == NULL ? NULL : posting_lines_event(facts->content, entry->event_id);
}

int64_t notice_words_start(const posting_view_facts *facts, const posting_alert_record *record) {
    const posts_entry *entry = posts_find(facts->posts, record->post_id);
    const posting_content_event *event = event_of(facts, record);
    if (event != NULL && event->has_core != 0) return event->start_utc;
    return entry == NULL ? 0 : entry->event_start_utc;
}

static bool is_blank(const unsigned char *text, size_t len, size_t place, size_t width) {
    const unsigned char *bytes = text + place;
    if (bytes[0] == ' ' || core_ascii_control(bytes[0])) return true;
    return json_utf8_hidden(bytes, width) && !json_utf8_in_emoji(text, len, place);
}

typedef struct title_line {
    posting_view_buf *buf;
    uint32_t shown;
    bool has_gap;
} title_line;

static bool is_joiner(const char *bytes, size_t width) {
    return width == sizeof title_joiner - 1u && memcmp(bytes, title_joiner, width) == 0;
}

static bool put_title_character(title_line *line, const char *bytes, size_t width) {
    uint32_t gap = line->has_gap ? 1u : 0u;
    uint32_t wanted = gap + 1u;
    uint32_t room = is_joiner(bytes, width) ? wanted + 1u : wanted;
    if (line->shown + room > NOTICE_WORDS_TITLE_CHARS) {
        posting_view_buf_cstr(line->buf, "...");
        return false;
    }
    if (line->has_gap) posting_view_buf_cstr(line->buf, " ");
    posting_view_buf_raw(line->buf, bytes, width);
    line->shown += wanted;
    line->has_gap = false;
    return true;
}

void notice_words_put_title(posting_view_buf *buf, const posting_content_event *event) {
    const unsigned char *name = (const unsigned char *)event->name;
    size_t len = event->name_len < sizeof event->name ? event->name_len : sizeof event->name;
    title_line line = {.buf = buf};
    for (size_t place = 0u; place < len;) {
        size_t width = json_utf8_seq_len(name + place, len - place);
        if (width == 0u || is_blank(name, len, place, width)) {
            line.has_gap = line.shown > 0u;
        } else if (!put_title_character(&line, event->name + place, width)) {
            return;
        }
        place += width == 0u ? 1u : width;
    }
}

static bool is_public(const posting_content_event *event) {
    if (event->has_core == 0 || event->has_name == 0 || event->name_len == 0) return false;
    return event->status == POSTING_CONTENT_STATUS_PUBLISHED || event->status == POSTING_CONTENT_STATUS_COMPLETED;
}

void notice_words_put_time(posting_view_buf *buf, const posting_view_facts *facts, int64_t utc) {
    posting_when_moment moment = {.utc = utc};
    rules_local_time local;
    if (facts->rules->zone_set != 0 && rules_utc_to_local(&facts->rules->zone, utc, &local)) {
        moment = (posting_when_moment){.utc = utc, .year = local.year, .month = local.month, .day = local.day,
                                       .hour = local.hour, .minute = local.minute, .weekday = local.weekday, .is_local = 1u};
    }
    posting_when_put_time(buf, &moment);
}

void notice_words_put_channel(posting_view_buf *buf, const posting_view_facts *facts, uint8_t channel) {
    posting_when_place place = {.channel = channel};
    for (uint32_t slot = 0; slot < DRAFTING_CHANNELS_CAP; slot++) {
        const drafting_channel *found = &facts->drafting->channels[slot];
        if (found->used == 0 || found->channel != channel || found->name_bytes > EDITORIAL_CHANNEL_NAME_MAX) continue;
        place.channel_name = (core_str_t){.ptr = found->name, .len = found->name_bytes};
    }
    posting_when_put_channel(buf, &place);
}

void notice_words_put_place(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    const posting_content_event *event = event_of(facts, record);
    int64_t start = notice_words_start(facts, record);
    if (record->channel != 0) notice_words_put_channel(buf, facts, record->channel);
    if (event != NULL && is_public(event)) {
        posting_view_buf_cstr(buf, record->channel != 0 ? ", \"" : "\"");
        notice_words_put_title(buf, event);
        posting_view_buf_cstr(buf, "\"");
    }
    if (start <= 0) return;
    posting_view_buf_cstr(buf, ", ");
    notice_words_put_time(buf, facts, start);
}
