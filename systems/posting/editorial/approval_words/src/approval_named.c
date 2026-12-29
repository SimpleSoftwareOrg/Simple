#include "systems/posting/editorial/approval_words/src/approval_named.h"

#include <string.h>

#include "systems/posting/shared/post_nights/post_nights.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

typedef struct named_night {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    int64_t start_utc;
    int64_t end_utc;
    uint8_t name_len;
    uint8_t status;
    uint8_t has_core;
    uint8_t reserved[5];
    char name[POSTING_EVENT_BOOK_NAME_MAX];
} named_night;

static bool is_off(uint8_t why) {
    return why == POSTING_APPROVAL_EVENT_GONE || why == POSTING_APPROVAL_EVENT_NOT_PUBLIC;
}

bool approval_named_is_off(const approval_words_post *post) {
    return is_off(posting_content_named_why(post->content, post->post_id).why);
}

void approval_named_say(posting_view_buf *buf, const approval_words_case *item) {
    const post_week_named named = posting_content_named_why(item->content, item->post_id);
    const posting_content_event *event = named.event_id == NULL ? NULL : posting_lines_event(item->content, named.event_id);
    if (!is_off(named.why)) {
        posting_view_buf_cstr(buf, "the post names an event that was not public. It is now: look at the post with show, then approve it.");
        return;
    }
    if (named.why == POSTING_APPROVAL_EVENT_GONE || event == NULL) {
        posting_view_buf_cstr(buf, "the post names an event that was removed from the calendar (");
        posting_view_buf_hex(buf, named.event_id, EDITORIAL_ID_BYTES);
        posting_view_buf_cstr(buf, "). Take it out of the post: call edit with `events`, the list without it.");
        return;
    }
    posting_view_buf_cstr(buf, "the post names the event on ");
    approval_words_moment(buf, item->content, event->start_utc);
    posting_view_buf_cstr(buf, " (");
    posting_view_buf_hex(buf, named.event_id, EDITORIAL_ID_BYTES);
    posting_view_buf_cstr(buf, "), and it is not published in the calendar. Publish it there, or take it out of the post:"
                               " call edit with `events`, the list without it.");
}

static named_night night_of(const posting_content_state *content, const uint8_t event_id[EDITORIAL_ID_BYTES]) {
    const posting_content_event *event = posting_lines_event(content, event_id);
    named_night night;
    memset(&night, 0, sizeof night);
    memcpy(night.event_id, event_id, sizeof night.event_id);
    if (event == NULL || event->has_core == 0) return night;
    night.has_core = 1u;
    night.start_utc = event->start_utc;
    night.end_utc = event->end_utc;
    night.status = event->status;
    night.name_len = event->name_len;
    memcpy(night.name, event->name, event->name_len);
    return night;
}

void approval_named_sheet(approval_sheet_sum *sum, const approval_words_post *post) {
    static const char words[] = "posting.sheet.names";
    const post_nights_row *row = post_nights_find(&post->content->names, post->post_id);
    if (row == NULL) return;
    approval_sheet_add(sum, words, sizeof words - 1u);
    for (uint32_t index = 0; index < row->count && index < POST_NIGHTS_MOST; index++) {
        const named_night night = night_of(post->content, row->event_ids[index]);
        approval_sheet_add(sum, &night, sizeof night);
    }
}
