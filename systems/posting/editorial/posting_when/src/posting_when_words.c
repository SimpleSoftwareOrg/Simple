#include "systems/posting/editorial/posting_when/posting_when.h"

typedef void (*posting_when_words)(posting_view_buf *buf, const posting_when_place *place,
                                   const posting_when_answer *answer);

static const char *const WEEKDAYS[7] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};
static const char *const MONTHS[12] = {"January", "February", "March", "April", "May", "June", "July", "August",
                                       "September", "October", "November", "December"};

static bool has_local(const posting_when_moment *moment) {
    return moment->is_local != 0 && moment->weekday < sizeof WEEKDAYS / sizeof WEEKDAYS[0] &&
           moment->month >= 1u && moment->month <= sizeof MONTHS / sizeof MONTHS[0];
}

static void put_clock(posting_view_buf *buf, const posting_when_moment *moment) {
    posting_view_buf_digits(buf, moment->hour, POSTING_VIEW_CLOCK_DIGITS);
    posting_view_buf_cstr(buf, ":");
    posting_view_buf_digits(buf, moment->minute, POSTING_VIEW_CLOCK_DIGITS);
}

static void put_utc(posting_view_buf *buf, const posting_when_moment *moment) {
    posting_view_buf_cstr(buf, "due_utc ");
    posting_view_buf_i64(buf, moment->utc);
}

void posting_when_put_day(posting_view_buf *buf, const posting_when_moment *moment) {
    if (!has_local(moment)) {
        put_utc(buf, moment);
        return;
    }
    posting_view_buf_cstr(buf, WEEKDAYS[moment->weekday]);
    posting_view_buf_cstr(buf, ", ");
    posting_view_buf_u64(buf, moment->day);
    posting_view_buf_cstr(buf, " ");
    posting_view_buf_cstr(buf, MONTHS[moment->month - 1u]);
    posting_view_buf_cstr(buf, " ");
    posting_view_buf_u64(buf, moment->year);
}

void posting_when_put_time(posting_view_buf *buf, const posting_when_moment *moment) {
    posting_when_put_day(buf, moment);
    if (!has_local(moment)) {
        return;
    }
    posting_view_buf_cstr(buf, " at ");
    put_clock(buf, moment);
}

void posting_when_put_channel(posting_view_buf *buf, const posting_when_place *place) {
    if (place->channel_name.ptr != NULL && place->channel_name.len > 0) {
        posting_view_buf_plain(buf, place->channel_name.ptr, place->channel_name.len);
        return;
    }
    posting_view_buf_cstr(buf, "channel ");
    posting_view_buf_u64(buf, place->channel);
}

static void put_post(posting_view_buf *buf, const posting_when_place *place) {
    if (place->title.ptr == NULL || place->title.len == 0) {
        posting_view_buf_cstr(buf, "This post");
        return;
    }
    posting_view_buf_cstr(buf, "The post for \"");
    posting_view_buf_plain(buf, place->title.ptr, place->title.len);
    posting_view_buf_cstr(buf, "\"");
}

static void put_at(posting_view_buf *buf, const posting_when_moment *moment) {
    if (!has_local(moment)) {
        put_utc(buf, moment);
        return;
    }
    posting_view_buf_cstr(buf, "at \"");
    posting_view_buf_day(buf, moment->year, moment->month, moment->day);
    posting_view_buf_cstr(buf, " ");
    put_clock(buf, moment);
    posting_view_buf_cstr(buf, "\"");
}

static void put_next(posting_view_buf *buf, const posting_when_answer *answer) {
    if (answer->has_next == 0) {
        posting_view_buf_cstr(buf, " No other time before the start works.");
        return;
    }
    posting_view_buf_cstr(buf, " The nearest time that works is ");
    posting_when_put_time(buf, &answer->next);
    posting_view_buf_cstr(buf, ": call schedule with ");
    put_at(buf, &answer->next);
    posting_view_buf_cstr(buf, ".");
}

static void put_now(posting_view_buf *buf, const posting_when_answer *answer) {
    if (answer->now_works != 0) {
        posting_view_buf_cstr(buf, " To send it right away, call schedule with at \"now\".");
    }
}

static bool posting_when_promise_is_plain(const posting_when_promise *promise) {
    return promise == NULL || (promise->kind == POSTING_WHEN_PROMISE_GOES && promise->is_later == 0u);
}

static void posting_when_put_sentence_end(posting_view_buf *buf, core_str_t words) {
    if (words.len == 0u || words.ptr[words.len - 1u] != '.') {
        posting_view_buf_cstr(buf, ".");
    }
}

static void posting_when_put_promise_lead(posting_view_buf *buf, const posting_when_place *place,
                                          const posting_when_answer *answer) {
    if (place->mode == EDITORIAL_MODE_MANUAL) {
        posting_view_buf_cstr(buf, " is ready for a person to post by hand on ");
    } else if (!posting_when_promise_is_plain(answer->promise)) {
        posting_view_buf_cstr(buf, " is planned for ");
    } else {
        posting_view_buf_cstr(buf, answer->form == POSTING_WHEN_FORM_NOW ? " goes out now on " : " goes out on ");
    }
}

static void posting_when_put_not_reason(posting_view_buf *buf, const posting_when_promise *promise) {
    if (promise == NULL || promise->words.len == 0u || promise->words.ptr == NULL) {
        posting_view_buf_cstr(buf, ".");
        return;
    }
    posting_view_buf_cstr(buf, ", but as things stand it will not go out: ");
    posting_view_buf_plain(buf, promise->words.ptr, promise->words.len);
    posting_when_put_sentence_end(buf, promise->words);
}

static void posting_when_put_promise_tail(posting_view_buf *buf, const posting_when_place *place,
                                          const posting_when_promise *promise) {
    if (place->mode == EDITORIAL_MODE_MANUAL || posting_when_promise_is_plain(promise)) {
        posting_view_buf_cstr(buf, ".");
    } else if (promise->kind == POSTING_WHEN_PROMISE_NOT) {
        posting_when_put_not_reason(buf, promise);
    } else if (promise->words.len > 0u && promise->words.ptr != NULL) {
        posting_view_buf_cstr(buf, "; ");
        posting_view_buf_plain(buf, promise->words.ptr, promise->words.len);
        posting_when_put_sentence_end(buf, promise->words);
    } else {
        posting_view_buf_cstr(buf, ".");
    }
}

static void say_planned(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer) {
    put_post(buf, place);
    posting_when_put_promise_lead(buf, place, answer);
    posting_when_put_channel(buf, place);
    posting_view_buf_cstr(buf, ": ");
    posting_when_put_time(buf, &answer->due);
    posting_view_buf_cstr(buf, " venue time (");
    put_utc(buf, &answer->due);
    posting_view_buf_cstr(buf, ")");
    posting_when_put_promise_tail(buf, place, answer->promise);
}

static void posting_when_put_past(posting_view_buf *buf, const posting_when_place *place,
                                  const posting_when_promise *promise) {
    if (place->mode != EDITORIAL_MODE_MANUAL && posting_when_promise_is_plain(promise)) {
        posting_view_buf_cstr(buf, " That time is already over: it goes out at once, or not at all when it is later"
                                   " than the limit for late posts.");
    } else if (promise != NULL && promise->kind == POSTING_WHEN_PROMISE_PLANNED && promise->is_later == 0u) {
        posting_view_buf_cstr(buf, " That time is already over: it is planned to go out at once, or not at all when"
                                   " it is later than the limit for late posts.");
    } else {
        posting_view_buf_cstr(buf, " That time is already over.");
    }
}

static void say_ok(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer) {
    say_planned(buf, place, answer);
    if (answer->form == POSTING_WHEN_FORM_NOW) {
        posting_view_buf_cstr(buf, " Call show to see how it went.");
        return;
    }
    if (answer->due.utc < answer->now_utc) {
        posting_when_put_past(buf, place, answer->promise);
        return;
    }
    if (answer->form == POSTING_WHEN_FORM_RHYTHM) {
        posting_view_buf_cstr(buf, " The channel's rhythm gives this time.");
    }
    posting_view_buf_cstr(buf, " To change it, call schedule with at \"YYYY-MM-DD HH:MM\"; to stop it, call withdraw.");
}

static void say_bad_text(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer) {
    (void)place;
    (void)answer;
    posting_view_buf_cstr(buf, "Refused: at must be a real date and time of the venue, written \"YYYY-MM-DD HH:MM\", or"
                               " \"now\".");
}

static void say_no_clock(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer) {
    (void)place;
    (void)answer;
    posting_view_buf_cstr(buf, "Not planned: the server does not know the time yet. Try again in a minute.");
}

static void say_no_zone(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer) {
    (void)place;
    (void)answer;
    posting_view_buf_cstr(buf, "Not planned: the venue's time zone is not set. An owner sets it with rule_set, kind zone;"
                               " until then only due_utc works.");
}

static void say_no_rhythm(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer) {
    posting_view_buf_cstr(buf, "Not planned: ");
    posting_when_put_channel(buf, place);
    posting_view_buf_cstr(buf, " has no rhythm, so say when: call schedule with at \"YYYY-MM-DD HH:MM\". An owner sets a"
                               " rhythm with rule_set, kind cadence.");
    put_now(buf, answer);
}

static void put_choice(posting_view_buf *buf, const posting_when_answer *answer, const posting_when_moment *choice) {
    put_utc(buf, choice);
    posting_view_buf_cstr(buf, " (");
    posting_when_put_time(buf, choice);
    if (choice->utc < answer->now_utc) {
        posting_view_buf_cstr(buf, ", already over");
    }
    if (choice->utc > answer->start.utc) {
        posting_view_buf_cstr(buf, ", after the start");
    }
    posting_view_buf_cstr(buf, ")");
}

static void put_choices(posting_view_buf *buf, const posting_when_answer *answer) {
    posting_view_buf_cstr(buf, " Call schedule with ");
    put_choice(buf, answer, &answer->due);
    posting_view_buf_cstr(buf, " for the earlier one, or with ");
    put_choice(buf, answer, &answer->other);
    posting_view_buf_cstr(buf, " for the later one.");
}

static void say_skipped(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer) {
    (void)place;
    posting_view_buf_cstr(buf, "Not planned: this hour does not exist on ");
    posting_when_put_day(buf, &answer->due);
    posting_view_buf_cstr(buf, ", because the clocks go forward.");
    put_choices(buf, answer);
}

static void say_double(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer) {
    (void)place;
    posting_view_buf_cstr(buf, "Not planned: this hour comes twice on ");
    posting_when_put_day(buf, &answer->due);
    posting_view_buf_cstr(buf, ", because the clocks go back.");
    put_choices(buf, answer);
}

static void say_past(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer) {
    (void)place;
    posting_view_buf_cstr(buf, "Not planned: ");
    posting_when_put_time(buf, &answer->due);
    posting_view_buf_cstr(buf, " is already over.");
    put_next(buf, answer);
    put_now(buf, answer);
}

static void say_after_start(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer) {
    (void)place;
    posting_view_buf_cstr(buf, "Not planned: what this post is about ");
    posting_view_buf_cstr(buf, answer->start.utc < answer->now_utc ? "already started on " : "starts before that, on ");
    posting_when_put_time(buf, &answer->start);
    posting_view_buf_cstr(buf, ".");
    if (answer->form == POSTING_WHEN_FORM_UTC && answer->has_next == 0 && answer->start.utc >= answer->now_utc) return;
    put_next(buf, answer);
}

static void say_quiet(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer) {
    posting_view_buf_cstr(buf, "Not planned: ");
    posting_when_put_day(buf, &answer->due);
    posting_view_buf_cstr(buf, " is a quiet day for ");
    posting_when_put_channel(buf, place);
    posting_view_buf_cstr(buf, ".");
    put_next(buf, answer);
}

static void say_full(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer) {
    posting_view_buf_cstr(buf, "Not planned: ");
    posting_when_put_channel(buf, place);
    posting_view_buf_cstr(buf, " already has ");
    posting_view_buf_u64(buf, answer->day_posts);
    posting_view_buf_cstr(buf, answer->day_posts == 1u ? " post on " : " posts on ");
    posting_when_put_day(buf, &answer->due);
    posting_view_buf_cstr(buf, ", and its limit is ");
    posting_view_buf_u64(buf, answer->day_limit);
    posting_view_buf_cstr(buf, " a day.");
    put_next(buf, answer);
    posting_view_buf_cstr(buf, " An owner can change the limit in the channel's rhythm (rule_set, kind cadence).");
}

static void say_none_left(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer) {
    posting_view_buf_cstr(buf, "Not planned: the rhythm of ");
    posting_when_put_channel(buf, place);
    posting_view_buf_cstr(buf, " gives no free time before the start on ");
    posting_when_put_time(buf, &answer->start);
    posting_view_buf_cstr(buf, ". Say when yourself with at \"YYYY-MM-DD HH:MM\".");
    put_next(buf, answer);
    put_now(buf, answer);
}

static void say_too_many(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer) {
    (void)answer;
    posting_view_buf_cstr(buf, "Not planned: ");
    posting_when_put_channel(buf, place);
    posting_view_buf_cstr(buf, " has too many planned posts to check its days (more than 256). Only due_utc works.");
}

static void posting_when_say_utc_raw(posting_view_buf *buf, const posting_when_promise *promise) {
    if (promise == NULL) return;
    if (promise->kind == POSTING_WHEN_PROMISE_NOT || promise->is_later != 0u) {
        posting_view_buf_plain(buf, promise->words.ptr, promise->words.len);
    }
}

void posting_when_say(posting_view_buf *buf, const posting_when_place *place, const posting_when_answer *answer) {
    static const posting_when_words SENTENCES[] = {
        [POSTING_WHEN_OK] = say_ok, [POSTING_WHEN_BAD_TEXT] = say_bad_text,
        [POSTING_WHEN_NO_CLOCK] = say_no_clock, [POSTING_WHEN_NO_ZONE] = say_no_zone,
        [POSTING_WHEN_NO_RHYTHM] = say_no_rhythm, [POSTING_WHEN_SKIPPED_HOUR] = say_skipped,
        [POSTING_WHEN_DOUBLE_HOUR] = say_double, [POSTING_WHEN_PAST] = say_past,
        [POSTING_WHEN_AFTER_START] = say_after_start, [POSTING_WHEN_QUIET_DAY] = say_quiet,
        [POSTING_WHEN_DAY_FULL] = say_full, [POSTING_WHEN_NO_TIME_LEFT] = say_none_left,
        [POSTING_WHEN_TOO_MANY] = say_too_many};
    size_t mark;
    if (buf == NULL || buf->overflow) return;
    if (answer->outcome == POSTING_WHEN_OK && answer->form == POSTING_WHEN_FORM_UTC && answer->due.is_local == 0) {
        posting_when_say_utc_raw(buf, answer->promise);
        return;
    }
    if (answer->outcome >= sizeof SENTENCES / sizeof SENTENCES[0]) return;
    mark = buf->used;
    SENTENCES[answer->outcome](buf, place, answer);
    if (buf->overflow) buf->used = mark;
}
