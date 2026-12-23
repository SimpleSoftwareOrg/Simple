#include "systems/posting/editorial/notice_setup/src/notice_setup_internal.h"

enum { MINUTES_PER_HOUR = 60 };

static void put_clock(posting_view_buf *buf, uint16_t minute) {
    posting_view_buf_digits(buf, minute / MINUTES_PER_HOUR, 2u);
    posting_view_buf_cstr(buf, ":");
    posting_view_buf_digits(buf, minute % MINUTES_PER_HOUR, 2u);
}

static void put_times(posting_view_buf *buf, const editorial_notices_set *settings) {
    posting_view_buf_cstr(buf, "Daily message at ");
    put_clock(buf, settings->daily_min);
    if (settings->quiet_from_min == settings->quiet_to_min) {
        posting_view_buf_cstr(buf, ". No quiet hours.\n");
        return;
    }
    posting_view_buf_cstr(buf, ". Quiet from ");
    put_clock(buf, settings->quiet_from_min);
    posting_view_buf_cstr(buf, " until ");
    put_clock(buf, settings->quiet_to_min);
    posting_view_buf_cstr(buf, ": nothing goes out then, urgent alerts wait too.\n");
}

static void put_missing(posting_view_buf *buf, const notices_facts *facts) {
    notices_moment now = notices_now(facts);
    if (now.is_known == 0) posting_view_buf_cstr(buf, "The time zone is not set (kind zone): no message can go.\n");
    if (posting_ask_approver_count(facts->access) == 0u) {
        posting_view_buf_cstr(buf, "Nobody may approve posts yet: no message can go.\n");
    }
}

static void put_last(posting_view_buf *buf, const notices_facts *facts) {
    if (facts->state->number == 0u) {
        posting_view_buf_cstr(buf, "No message was written yet.\n");
        return;
    }
    posting_view_buf_cstr(buf, "Last message: ");
    notice_words_put_time(buf, &facts->words, facts->state->last_us / 1000000);
    posting_view_buf_cstr(buf, ", alerts: ");
    posting_view_buf_u64(buf, facts->state->last_alerts);
    posting_view_buf_cstr(buf, ".\n");
}

void notice_setup_show(notice_setup_run *run, const editorial_notices_set *settings) {
    posting_view_buf *buf = &run->reply;
    notice_words_list *list = &run->scratch->list;
    posting_view_buf_cstr(buf, settings->enabled != 0 ? "Messages about alerts are on.\n"
                                                      : "Messages about alerts are off: nothing is sent to a chat.\n");
    put_times(buf, settings);
    put_missing(buf, &run->facts);
    put_last(buf, &run->facts);
    notices_pick(&run->facts, NOTICES_CLASS_DAILY, list);
    if (list->count == 0u) {
        posting_view_buf_cstr(buf, "Nothing new to tell now.\n");
        return;
    }
    posting_view_buf_cstr(buf, "The next message would say:\n");
    notice_words_write(buf, &run->facts.words, list, &run->scratch->room);
    posting_view_buf_cstr(buf, "\n");
}
