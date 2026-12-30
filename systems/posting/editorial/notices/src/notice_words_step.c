#include <string.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/notices/notice_words.h"

enum { STEP_NAMES = 6 };

typedef struct step_sentence {
    const char *name;
    const char *text;
} step_sentence;

static const step_sentence SENTENCES[STEP_NAMES] = {
    {"approve", "look at it with show"},
    {"withdraw", "look at it with show, then call withdraw"},
    {"edit", "look at it with show, then call edit and approve it"},
    {"show", "look at it with show"},
    {"manual_posted", "post it by hand, then call manual_posted"},
    {"review", "look at it with alerts"},
};

static size_t place_of(const posting_view_buf *buf, size_t from, const char *mark) {
    size_t len = strlen(mark);
    for (size_t place = from; place + len <= buf->used; place++) {
        if (memcmp(buf->data + place, mark, len) == 0) return place;
    }
    return SIZE_MAX;
}

static bool keep_after(posting_view_buf *buf, size_t start, const char *mark) {
    size_t place = place_of(buf, start, mark);
    size_t skip = strlen(mark);
    if (place == SIZE_MAX) {
        buf->used = start;
        return false;
    }
    memmove(buf->data + start, buf->data + place + skip, buf->used - place - skip);
    buf->used -= place + skip - start;
    if (buf->used > start && buf->data[buf->used - 1u] == '\n') buf->used -= 1u;
    return true;
}

void notice_words_put_not_sent(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    size_t start = buf->used;
    size_t end;
    if (!posting_rows_put_not_sent(buf, facts, record) || !keep_after(buf, start, " reason=")) return;
    end = place_of(buf, start, " action=");
    if (end != SIZE_MAX) buf->used = end;
}

static void put_named(posting_view_buf *buf, const char *name) {
    if (core_str_starts_with(core_str_from_cstr(name), core_str_from_cstr("resolve"))) {
        posting_view_buf_cstr(buf, "do nothing else with this post first; look whether it is online, then call ");
        posting_view_buf_cstr(buf, name);
        return;
    }
    for (size_t index = 0; index < STEP_NAMES; index++) {
        if (!core_str_same(SENTENCES[index].name, name)) continue;
        posting_view_buf_cstr(buf, SENTENCES[index].text);
        return;
    }
    posting_view_buf_cstr(buf, "ask for alerts, the step there is ");
    posting_view_buf_cstr(buf, name);
}

static void put_desk_step(posting_view_buf *buf, uint8_t reason, const char *name) {
    const char *text = posting_alerts_stop_action_text(reason);
    if (reason == 0 || reason > POSTING_ALERT_DESK_STOP_MAX) text = "Look at the console.";
    posting_view_buf_cstr(buf, text);
    if (core_str_find(core_str_from_cstr(text), core_str_from_cstr("clear the stop")) != CORE_NPOS) return;
    posting_view_buf_cstr(buf, " Then call ");
    posting_view_buf_cstr(buf, name);
}

static void hide_number(posting_view_buf *buf, size_t start) {
    static const char LOOK[] = "whether message ";
    static const char KNOWN[] = "whether the message that Simple knows";
    const size_t place = place_of(buf, start, LOOK);
    const size_t tail = place == SIZE_MAX ? SIZE_MAX : place_of(buf, place, " is this post");
    size_t left;
    if (tail == SIZE_MAX) return;
    left = buf->used - tail;
    if (place + sizeof KNOWN - 1u + left > buf->cap) {
        buf->overflow = true;
        return;
    }
    memmove(buf->data + place + sizeof KNOWN - 1u, buf->data + tail, left);
    memcpy(buf->data + place, KNOWN, sizeof KNOWN - 1u);
    buf->used = place + sizeof KNOWN - 1u + left;
}

static void notice_words_strip_refuse_ticks(posting_view_buf *buf, size_t start) {
    static const char WITH_TICKS[] = "look at it with show; `approve` refuses this post now, and show says why";
    static const char PLAIN[] = "look at it with show; approve refuses it now, and show says why";
    size_t len = buf->used - start;
    if (len != sizeof WITH_TICKS - 1u || memcmp(buf->data + start, WITH_TICKS, len) != 0) return;
    memcpy(buf->data + start, PLAIN, sizeof PLAIN - 1u);
    buf->used = start + sizeof PLAIN - 1u;
}

static bool put_shared_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    size_t start = buf->used;
    if (!posting_rows_put_not_sent(buf, facts, record)) posting_view_put_alert_action(buf, facts, record);
    if (buf->overflow) return true;
    if (!keep_after(buf, start, " do=")) return false;
    hide_number(buf, start);
    notice_words_strip_refuse_ticks(buf, start);
    return true;
}

static void notice_words_put_approve(posting_view_buf *buf, const posting_view_facts *facts,
                                     const posting_alert_record *record) {
    uint8_t verdict = posting_facts_may_approve(facts, posts_find(facts->posts, record->post_id));
    if (verdict == POSTING_APPROVE_TAKES) {
        posting_view_buf_cstr(buf, "look at it with show, then approve it");
    } else if (verdict == POSTING_APPROVE_REFUSES) {
        posting_view_buf_cstr(buf, "look at it with show; approve refuses it now, and show says why");
    } else {
        posting_view_buf_cstr(buf, "look at it with show");
    }
}

void notice_words_put_step(posting_view_buf *buf, const posting_view_facts *facts, const posting_alert_record *record) {
    posting_alert_action action = posting_alerts_action(record->kind, record->reason, posting_alerts_has_post(record));
    if (put_shared_step(buf, facts, record)) return;
    if (record->kind == POSTING_ALERT_DESK_STOPPED) put_desk_step(buf, record->reason, action.name);
    else if (core_str_same(action.name, "approve")) notice_words_put_approve(buf, facts, record);
    else put_named(buf, action.name);
}
