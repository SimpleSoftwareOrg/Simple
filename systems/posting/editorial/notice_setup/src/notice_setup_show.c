#include "lib/base/core/units.h"
#include "systems/posting/editorial/notice_setup/src/notice_setup_internal.h"

enum { MINUTES_PER_HOUR = 60 };
enum { CHAT_SHOWN = 10000, CHAT_SHOWN_DIGITS = 4 };

static const char SHOW_ON[] = "Messages about alerts are on.\n";
static const char SHOW_OFF[] = "Messages about alerts are off: nothing is sent to a chat.\n";
static const char SHOW_DAILY[] = "Daily message at ";
static const char SHOW_QUIET[] = ". Quiet from ";
static const char SHOW_UNTIL[] = " until ";
static const char SHOW_QUIET_END[] = ": nothing goes out then, urgent alerts wait too.\n";
static const char SHOW_NO_ZONE[] = "The time zone is not set (kind zone): no message can go.\n";
static const char SHOW_NOBODY[] = "Nobody may approve posts yet: no message can go.\n";
static const char SHOW_LAST[] = "Last message: ";
static const char SHOW_ALERTS[] = ", alerts: ";
static const char SHOW_CHAT[] = "Chat: set, its number ends in ";
static const char SHOW_CHAT_END[] = ". Simple cannot see who is in it: make sure that only staff are.\n";
static const char SHOW_NEXT[] = "The next message about alerts would say:\n";

enum { SHOW_NUMBERS_BYTES = 64 };

_Static_assert(sizeof SHOW_ON <= sizeof SHOW_OFF, "the words for off are the longer ones");
_Static_assert(sizeof SHOW_OFF + sizeof SHOW_DAILY + sizeof SHOW_QUIET + sizeof SHOW_UNTIL + sizeof SHOW_QUIET_END + sizeof SHOW_NO_ZONE + sizeof SHOW_NOBODY +
                       sizeof SHOW_LAST + sizeof SHOW_ALERTS + sizeof SHOW_CHAT + sizeof SHOW_CHAT_END + sizeof SHOW_NEXT + SHOW_NUMBERS_BYTES +
                       POSTING_WHEN_TIME_BYTES + NOTICE_SETUP_END_BYTES + NOTICE_WORDS_TEXT_MAX <= NOTICE_SETUP_REPLY_BYTES,
               "the longest answer has room for a whole message to the chat");

static void put_clock(posting_view_buf *buf, uint16_t minute) {
    posting_view_buf_digits(buf, minute / MINUTES_PER_HOUR, POSTING_VIEW_CLOCK_DIGITS);
    posting_view_buf_cstr(buf, ":");
    posting_view_buf_digits(buf, minute % MINUTES_PER_HOUR, POSTING_VIEW_CLOCK_DIGITS);
}

static void put_times(posting_view_buf *buf, const editorial_notices_set *settings) {
    posting_view_buf_cstr(buf, SHOW_DAILY);
    put_clock(buf, settings->daily_min);
    if (settings->quiet_from_min == settings->quiet_to_min) {
        posting_view_buf_cstr(buf, ". No quiet hours.\n");
        return;
    }
    posting_view_buf_cstr(buf, SHOW_QUIET);
    put_clock(buf, settings->quiet_from_min);
    posting_view_buf_cstr(buf, SHOW_UNTIL);
    put_clock(buf, settings->quiet_to_min);
    posting_view_buf_cstr(buf, SHOW_QUIET_END);
}

static void put_missing(posting_view_buf *buf, const notices_facts *facts) {
    notices_moment now = notices_now(facts);
    if (now.is_known == 0) posting_view_buf_cstr(buf, SHOW_NO_ZONE);
    if (posting_ask_approver_count(facts->access) == 0u) {
        posting_view_buf_cstr(buf, SHOW_NOBODY);
    }
}

static void put_last(posting_view_buf *buf, const notices_facts *facts, const editorial_notices_set *settings) {
    if (facts->state->number == 0u) {
        posting_view_buf_cstr(buf, "No message was written yet.\n");
        return;
    }
    posting_view_buf_cstr(buf, SHOW_LAST);
    notice_words_put_time(buf, &facts->words, facts->state->last_us / CORE_MICROS_PER_SECOND);
    posting_view_buf_cstr(buf, SHOW_ALERTS);
    posting_view_buf_u64(buf, facts->state->last_alerts);
    posting_view_buf_cstr(buf, ".\n");
    notice_setup_put_end(buf, facts, settings);
}

static void put_chat(posting_view_buf *buf, const editorial_notices_set *settings) {
    uint64_t last = 0u;
    if (settings->chat_id == 0) {
        posting_view_buf_cstr(buf, "No chat is set.\n");
        return;
    }
    last = (uint64_t)-(settings->chat_id % CHAT_SHOWN);
    posting_view_buf_cstr(buf, SHOW_CHAT);
    posting_view_buf_digits(buf, last, CHAT_SHOWN_DIGITS);
    posting_view_buf_cstr(buf, SHOW_CHAT_END);
}

static void put_next(notice_setup_run *run, const editorial_notices_set *settings) {
    posting_view_buf *buf = &run->reply;
    notice_words_list *list = &run->scratch->list;
    if (settings->chat_id != run->facts.state->settings.chat_id && run->facts.state->told_count > 0u) {
        posting_view_buf_cstr(buf, "The new chat was told nothing yet: it hears of every open alert.\n");
        return;
    }
    notices_pick(&run->facts, NOTICES_CLASS_DAILY, list);
    if (list->count == 0u && list->unsure == 0u) {
        posting_view_buf_cstr(buf, "Nothing new to tell now.\n");
        return;
    }
    posting_view_buf_cstr(buf, SHOW_NEXT);
    posting_approve_reset(&run->scratch->approve_ask);
    run->facts.words.approve_ask = &run->scratch->approve_ask;
    notice_words_write(buf, &run->facts.words, list, &run->scratch->room);
    posting_view_buf_cstr(buf, "\n");
}

void notice_setup_show(notice_setup_run *run, const editorial_notices_set *settings) {
    posting_view_buf *buf = &run->reply;
    posting_view_buf_cstr(buf, settings->enabled != 0 ? SHOW_ON
                                                      : SHOW_OFF);
    notice_setup_put_stop(buf, &run->scratch->after, settings);
    put_chat(buf, settings);
    put_times(buf, settings);
    put_missing(buf, &run->facts);
    put_last(buf, &run->facts, settings);
    notice_setup_put_first(buf, run->facts.state, settings);
    put_next(run, settings);
}
