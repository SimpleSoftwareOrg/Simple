#include "systems/posting/editorial/missed_words/missed_words.h"

#include <stddef.h>

#include "systems/posting/shared/posting_phase/posting_phase.h"

static const char *cause_text(uint8_t cause) {
    if (cause == MISSED_WORDS_SERVER_DOWN) return "the server was not running; ";
    if (cause == MISSED_WORDS_CHANNEL_OFF) return "the channel was switched off; ";
    if (cause == MISSED_WORDS_CHANNEL_STOPPED) return "the channel had stopped after a failure; ";
    return "";
}

void missed_words_why(posting_view_buf *buf, uint8_t cause, uint32_t limit_s) {
    if (cause == MISSED_WORDS_BEGUN) {
        posting_view_buf_cstr(buf, "the event has already begun");
        return;
    }
    if (cause == MISSED_WORDS_BY_HAND) {
        posting_view_buf_cstr(buf, "its time came while the channel was worked by hand");
        return;
    }
    posting_view_buf_cstr(buf, cause_text(cause));
    posting_view_buf_cstr(buf, "it was more than ");
    posting_view_buf_length(buf, limit_s);
    posting_view_buf_cstr(buf, " late");
}

static void put_count(posting_view_buf *buf, const char *label, uint64_t count) {
    posting_view_buf_cstr(buf, label);
    posting_view_buf_u64(buf, count);
}

void missed_words_not_sent(posting_view_buf *buf, const missed_words_old *old) {
    put_count(buf, "alert kind=posts_not_sent channel=", old->channel);
    put_count(buf, " severity=info count=", old->count);
    put_count(buf, " reason=", old->count);
    posting_view_buf_cstr(buf, old->count == 1u ? " approved post was" : " approved posts were");
    posting_view_buf_cstr(buf, " not sent, because the channel was switched off at the planned time");
    if (old->ahead == 0) {
        posting_view_buf_cstr(buf, " action=none do=nothing, the events have begun or are over\n");
        return;
    }
    posting_view_buf_cstr(buf, " action=waiting do=");
    put_count(buf, "look at waiting, ", old->ahead);
    posting_view_buf_cstr(buf, " can still be scheduled again");
    posting_view_buf_put_shut(buf, POSTING_SENDS);
    posting_view_buf_cstr(buf, "\n");
}

static void missed_words_put_waiting(posting_view_buf *buf, uint32_t waiting) {
    put_count(buf, "", waiting);
    if (waiting == 1u) {
        posting_view_buf_cstr(buf, " approved post waits since its planned time and can still go out by itself");
        return;
    }
    posting_view_buf_cstr(buf, " approved posts wait since their planned time and can still go out by themselves");
}

static void missed_words_put_late(posting_view_buf *buf, uint32_t late) {
    put_count(buf, "", late);
    posting_view_buf_cstr(buf, late == 1u ? " approved post is" : " approved posts are");
    posting_view_buf_cstr(buf, " too late to go out by now");
}

static void missed_words_put_edits(posting_view_buf *buf, uint32_t edits, bool has_posts) {
    if (has_posts) {
        put_count(buf, " and ", edits);
        posting_view_buf_cstr(buf, edits == 1u ? " correction" : " corrections");
        return;
    }
    put_count(buf, "", edits);
    posting_view_buf_cstr(buf, edits == 1u ? " approved correction waits" : " approved corrections wait");
}

static void missed_words_put_held_cause(posting_view_buf *buf, const missed_words_held *held) {
    posting_view_buf_cstr(buf, ", because ");
    if (held->no_key) {
        posting_view_buf_cstr(buf, "the key of this channel is missing on the server");
        return;
    }
    posting_view_buf_cstr(buf, held->is_disabled ? "the channel is disabled" : "the channel is switched off");
}

static void missed_words_put_held_posts(posting_view_buf *buf, uint32_t waiting, uint32_t late) {
    if (waiting != 0u) missed_words_put_waiting(buf, waiting);
    if (waiting != 0u && late != 0u) posting_view_buf_cstr(buf, ", and ");
    if (late != 0u) missed_words_put_late(buf, late);
}

static void missed_words_put_held_refused(posting_view_buf *buf, uint32_t refused) {
    put_count(buf, "", refused);
    posting_view_buf_cstr(buf, refused == 1u ? " approved text does not go out, also when the channel runs again: it needs another text or a new yes"
                                             : " approved texts do not go out, also when the channel runs again: they need another text or a new yes");
}

static void missed_words_put_held_by_hand(posting_view_buf *buf, uint32_t by_hand) {
    put_count(buf, "", by_hand);
    posting_view_buf_cstr(buf, by_hand == 1u ? " approved correction has to be made by hand in the channel"
                                             : " approved corrections have to be made by hand in the channel");
}

static void missed_words_put_held_quiet(posting_view_buf *buf, uint32_t quiet) {
    put_count(buf, "", quiet);
    posting_view_buf_cstr(buf, quiet == 1u ? " approved post does not go out" : " approved posts do not go out");
    posting_view_buf_cstr(buf, ", also when the channel runs again: today became a quiet day");
}

static uint32_t missed_words_for_a_person(const missed_words_held *held) {
    return held->refused + held->by_hand + held->quiet;
}

static bool missed_words_waits_for_a_person(const missed_words_held *held) {
    return missed_words_for_a_person(held) != 0u && missed_words_for_a_person(held) == held->count;
}

static void missed_words_put_for_a_person(posting_view_buf *buf, const missed_words_held *held, bool is_after) {
    const struct {
        void (*put)(posting_view_buf *buf, uint32_t count);
        uint32_t count;
    } parts[] = {{missed_words_put_held_refused, held->refused}, {missed_words_put_held_quiet, held->quiet},
                 {missed_words_put_held_by_hand, held->by_hand}};
    for (size_t index = 0; index < sizeof parts / sizeof parts[0]; index++) {
        if (parts[index].count == 0u) continue;
        posting_view_buf_cstr(buf, is_after ? "; " : "");
        parts[index].put(buf, parts[index].count);
        is_after = true;
    }
}

static void missed_words_put_held_reason(posting_view_buf *buf, const missed_words_held *held) {
    const bool is_plain = held->waiting == 0u && held->edits == 0u && held->late == 0u && missed_words_for_a_person(held) == 0u;
    const uint32_t late = is_plain ? held->count : held->late;
    posting_view_buf_cstr(buf, " reason=");
    if (missed_words_waits_for_a_person(held)) {
        missed_words_put_for_a_person(buf, held, false);
        return;
    }
    missed_words_put_held_posts(buf, held->waiting, late);
    if (held->edits != 0u) missed_words_put_edits(buf, held->edits, held->waiting != 0u || late != 0u);
    missed_words_put_held_cause(buf, held);
    missed_words_put_for_a_person(buf, held, true);
}

static void missed_words_put_held_ahead(posting_view_buf *buf, uint32_t ahead) {
    if (ahead == 0u) return;
    put_count(buf, "; ", ahead);
    posting_view_buf_cstr(buf, " can still go out: let the channel run again and then schedule it for a new time");
}

static void put_step_channel(posting_view_buf *buf, const char *action, uint8_t channel) {
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", action);
    posting_view_buf_part_end(buf);
    put_count(buf, " channel=", channel);
}

static void missed_words_put_person_step(posting_view_buf *buf, const missed_words_held *held) {
    if (held->by_hand != held->count) {
        posting_view_buf_cstr(buf, held->count == 1u ? " action=waiting do=look at waiting and do what its row says"
                                                     : " action=waiting do=look at waiting and do what its rows say");
        return;
    }
    posting_view_buf_cstr(buf, held->by_hand == 1u ? " action=waiting do=make it in the channel by hand, as its row in waiting says"
                                                   : " action=waiting do=make them in the channel by hand, as their rows in waiting say");
}

static bool missed_words_asks_to_open(const missed_words_held *held) {
    return held->no_key || held->waiting != 0u || held->edits != 0u;
}

static void missed_words_put_open_step(posting_view_buf *buf, const missed_words_held *held) {
    if (held->no_key) put_step_channel(buf, "show", held->channel);
    else put_step_channel(buf, held->is_disabled ? "channel_set" : "switch_set", held->channel);
    posting_view_buf_cstr(buf, " do=");
    if (buf->shut != 0u) posting_view_buf_put_closed(buf);
    else if (held->no_key) posting_view_buf_cstr(buf, "put the key for this channel in place on the server");
    else posting_view_buf_cstr(buf, held->is_disabled ? "switch the channel on in its settings" : "switch publishing on with switch_set");
}

static void missed_words_put_held_step(posting_view_buf *buf, const missed_words_held *held) {
    if (missed_words_waits_for_a_person(held)) {
        missed_words_put_person_step(buf, held);
        return;
    }
    if ((missed_words_asks_to_open(held) || held->ahead != 0u) && posting_view_buf_put_read_step(buf)) return;
    if (missed_words_asks_to_open(held)) {
        missed_words_put_open_step(buf, held);
        if (held->late != 0u) posting_view_buf_cstr(buf, "; look at waiting and withdraw what is no longer wanted");
    } else {
        posting_view_buf_cstr(buf, " action=waiting do=look at waiting and withdraw what is no longer wanted");
    }
    missed_words_put_held_ahead(buf, held->ahead);
}

void missed_words_too_late(posting_view_buf *buf, const missed_words_held *held) {
    put_count(buf, "alert kind=posts_held channel=", held->channel);
    put_count(buf, " severity=info count=", held->count);
    missed_words_put_held_reason(buf, held);
    missed_words_put_held_step(buf, held);
    if (missed_words_for_a_person(held) != 0u && !missed_words_waits_for_a_person(held)) {
        posting_view_buf_cstr(buf, "; then look at waiting and do what its rows say");
    }
    posting_view_buf_cstr(buf, "\n");
}

const char *missed_words_over(uint8_t phase) {
    if (phase == POSTING_PHASE_OVER) return "the event is over, nothing to do";
    if (phase == POSTING_PHASE_BEGUN) return "the event has begun, nothing to do";
    return NULL;
}

const char *missed_words_unclear(bool looks) {
    return looks ? "nothing yet: Simple is still looking whether the post is online" : "look whether this post is online and call resolve";
}
