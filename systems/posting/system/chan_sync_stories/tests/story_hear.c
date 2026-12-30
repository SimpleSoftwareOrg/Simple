#include <string.h>

#include "lib/sim/testfit/testfit.h"

#include "systems/posting/system/chan_sync_stories/tests/story_world.h"
#include "systems/posting/shared/posting_calls/posting_calls.h"

static bool makes_a_post(uint16_t operation) {
    return operation == CHANNELS_OP_SEND;
}

static bool is_change(uint16_t operation) {
    return operation == CHANNELS_OP_EDIT || operation == CHANNELS_OP_DELETE;
}

static void judge_time(const story_pub *pub, story_view *view) {
    if (story_utc() > pub->due_utc + STORY_LIMIT_S) story_break(STORY_RULE_IN_TIME, "a new post leaves after the missed limit");
    if (view->has_public == 0 || story_utc() < view->public_utc) return;
    if (story_utc() - view->public_utc < STORY_GAP_S) story_break(STORY_RULE_APART, "a new post leaves inside the gap");
}

static void judge_shut(const story_view *view, uint16_t operation) {
    if (!makes_a_post(operation) && !is_change(operation)) return;
    if (view->is_on == 0) story_break(STORY_RULE_SHUT, "a call for a channel that is switched off");
    if (view->is_enabled == 0) story_break(STORY_RULE_SHUT, "a call for a channel that is disabled");
    if (view->is_by_hand != 0) story_break(STORY_RULE_SHUT, "a call for a channel that is worked by hand");
    if (view->is_stopped != 0) story_break(STORY_RULE_SHUT, "a call for a channel that is stopped");
}

static void hear_want(const unsigned char *payload) {
    story_world *world = story_now();
    outcall_want want;
    channels_call_arg arg;
    memcpy(&want, payload, sizeof want);
    memcpy(&arg, want.arg, sizeof arg);
    if (arg.channel < 1 || arg.channel > STORY_CHANNELS) return;
    story_note("call wanted, operation", arg.channel, want.operation);
    judge_shut(&world->views[arg.channel], want.operation);
    if (world->now_s < world->views[arg.channel].quiet_until_s) {
        story_break(STORY_RULE_APART, "a call before the wait is over that the other side asked for");
    }
    if (makes_a_post(want.operation)) judge_time(&world->pubs[story_find(arg.pub_id)], &world->views[arg.channel]);
    if (world->calls[arg.channel].state != STORY_CALL_NONE) story_break(STORY_RULE_SHUT, "a second call beside one that is out");
    world->calls[arg.channel] = (story_call){.state = STORY_CALL_WAITS, .number = want.call, .pub = story_find(arg.pub_id),
                                             .operation = want.operation, .service = testfit_u8(want.service)};
}

static void hear_started(const unsigned char *payload) {
    channels_started event;
    uint32_t pub;
    memcpy(&event, payload, sizeof event);
    pub = story_find(event.pub_id);
    if (pub != STORY_NOBODY) posting_calls_note_started(story_row(pub), event.operation);
}

static void end_pub(uint32_t pub, story_end end) {
    story_world *world = story_now();
    story_pub *ended = &world->pubs[pub];
    ended->end = end;
    if (ended->operation != CHANNELS_OP_SEND) world->pubs[ended->target].is_changing = 0;
}

static void judge_live(const story_pub *pub, uint16_t operation) {
    const story_pub *target = &story_now()->pubs[pub->target];
    if (operation == CHANNELS_OP_EDIT) return;
    if (operation == CHANNELS_OP_DELETE && target->is_online != 0) {
        story_break(STORY_RULE_TRUE_WORDS, "a deletion is called done and the message is still online");
    }
    if (operation != CHANNELS_OP_DELETE && pub->was_online == 0) story_break(STORY_RULE_TRUE_WORDS, "a post is called live and was never made");
}

static void hear_live(uint32_t pub, uint16_t operation) {
    const story_pub *ended = &story_now()->pubs[pub];
    judge_live(ended, operation);
    if (operation == CHANNELS_OP_DELETE) story_row(ended->target)->is_closed = 1;
    if (ended->operation == CHANNELS_OP_SEND) posting_book_note_arrived(story_row(pub));
    end_pub(pub, STORY_ENDED);
}

static void hear_refused(uint32_t pub, const channels_ended *event) {
    const story_pub *ended = &story_now()->pubs[pub];
    const bool was_asked = event->call != 0 && event->operation != CHANNELS_OP_CHECK;
    posting_book_pub *row = story_row(pub);
    if (was_asked && story_now()->views[ended->channel].was_refused == 0) {
        story_break(STORY_RULE_TRUE_WORDS, "it is called refused and nobody refused it");
    }
    if (ended->operation == CHANNELS_OP_DELETE) posting_book_note_deletion(story_row(ended->target), POSTING_BOOK_DELETION_REFUSED);
    if (ended->operation == CHANNELS_OP_SEND && row->state != POSTING_BOOK_PUB_LIVE) {
        if (ended->was_online != 0) story_break(STORY_RULE_TRUE_WORDS, "a post is called not sent and its message was made");
        row->state = POSTING_BOOK_PUB_FAILED;
        posting_book_note_settled(row);
    }
    end_pub(pub, STORY_ENDED);
}

static void hear_unknown(uint32_t pub, const channels_ended *event) {
    const story_pub *ended = &story_now()->pubs[pub];
    const story_call *call = &story_now()->calls[event->channel];
    if (event->reason == CHANNELS_UNKNOWN_RESTART && call->state == STORY_CALL_WAITS && call->number == event->call) {
        story_break(STORY_RULE_TRUE_WORDS, "a call that has not left is called unknown");
    }
    if (ended->operation == CHANNELS_OP_SEND) story_row(pub)->state = POSTING_BOOK_PUB_UNKNOWN;
    if (ended->operation == CHANNELS_OP_DELETE) posting_book_note_deletion(story_row(ended->target), POSTING_BOOK_DELETION_LOST);
}

static void note_public(const channels_ended *event) {
    story_view *view = &story_now()->views[event->channel];
    if (event->operation != CHANNELS_OP_SEND || (event->result != CHANNELS_RESULT_LIVE && event->result != CHANNELS_RESULT_UNKNOWN)) return;
    if (event->outcall_outcome == OUTCALL_OUTCOME_UNAUTHORIZED) return;
    view->has_public = 1;
    view->public_utc = story_utc();
}

static void judge_word(uint32_t pub, const channels_ended *event) {
    if (event->result == CHANNELS_RESULT_LIVE) hear_live(pub, event->operation);
    if (event->result == CHANNELS_RESULT_CONTENT_REFUSED) hear_refused(pub, event);
    if (event->result == CHANNELS_RESULT_UNKNOWN) hear_unknown(pub, event);
}

static void hear_ended(const unsigned char *payload) {
    channels_ended event;
    posting_calls_end end;
    uint32_t pub;
    memcpy(&event, payload, sizeof event);
    pub = story_find(event.pub_id);
    if (event.channel < 1 || event.channel > STORY_CHANNELS) return;
    story_note("ended, result", event.channel, event.result);
    if (pub == STORY_NOBODY) {
        if (event.call == 0) story_now()->views[event.channel].has_room_again = 1;
        return;
    }
    note_public(&event);
    judge_word(pub, &event);
    end = (posting_calls_end){.operation = event.operation, .http_status = event.http_status, .step = event.step,
                              .result = event.result, .outcome = event.outcall_outcome};
    posting_calls_note_ended(story_row(pub), &end);
}

static void judge_stop(const channels_alert *event, story_view *view) {
    const bool is_for_key = event->reason == CHANNELS_ALERT_AUTH_EXPIRED || event->reason == CHANNELS_ALERT_NOT_CONFIGURED;
    if (is_for_key && view->lost_its_key == 0) story_break(STORY_RULE_STOPS, "a channel stops for its key and no key was refused");
    if (event->reason == CHANNELS_ALERT_REPEATED_FAILURE && view->misses < CHAN_SYNC_ALERT_STREAK) {
        story_break(STORY_RULE_STOPS, "a channel stops for its failures and had fewer than five");
    }
    if (view->is_stopped != 0) story_break(STORY_RULE_STOPS, "a stop is told twice");
    view->is_stopped = 1;
}

static void hear_alert(const unsigned char *payload) {
    channels_alert event;
    uint32_t pub;
    memcpy(&event, payload, sizeof event);
    if (event.channel < 1 || event.channel > STORY_CHANNELS) return;
    story_note("alert, reason", event.channel, event.reason);
    if (event.stopped != 0) judge_stop(&event, &story_now()->views[event.channel]);
    pub = story_find(event.pub_id);
    if (event.reason != CHANNELS_ALERT_UNKNOWN_GAVE_UP || pub == STORY_NOBODY) return;
    if (story_now()->pubs[pub].operation == CHANNELS_OP_SEND) {
        story_row(pub)->state = POSTING_BOOK_PUB_WAITS;
        story_row(pub)->wait_reason = POSTING_BOOK_WAIT_UNKNOWN;
    }
    end_pub(pub, STORY_NAMED);
}

static void hear_wake(const unsigned char *payload) {
    story_world *world = story_now();
    clock_wake wake;
    uint32_t due_s;
    memcpy(&wake, payload, sizeof wake);
    due_s = world->now_s + (wake.after_s > 1u ? wake.after_s : 1u);
    if (world->wake_at_s == 0 || due_s < world->wake_at_s) world->wake_at_s = due_s;
}

void story_hear_output(uint16_t kind, const unsigned char *payload, uint32_t bytes) {
    (void)bytes;
    if (kind == CHANNELS_STARTED) hear_started(payload);
    if (kind == CHANNELS_OUTCALL_WANT) hear_want(payload);
    if (kind == CHANNELS_ENDED) hear_ended(payload);
    if (kind == CHANNELS_ALERT) hear_alert(payload);
    if (kind == CHANNELS_CLOCK_WAKE) hear_wake(payload);
}
