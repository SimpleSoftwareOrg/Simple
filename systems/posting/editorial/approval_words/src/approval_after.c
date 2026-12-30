#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/goes_out/goes_out.h"
#include "systems/posting/editorial/posting_words/posting_words.h"

typedef struct waits_words {
    const char *because;
    const char *until;
    uint8_t waits;
    uint8_t reserved[7];
} waits_words;

static const waits_words WAITS[] = {
    {.waits = APPROVAL_WORDS_WAITS_OLD, .because = "the old message of this post may still be online, `alerts` says what to do", .until = "it is gone"},
    {.waits = APPROVAL_WORDS_WAITS_PLACE, .because = "no place is set for this post, `route_ids_set` sets one", .until = "that is done"},
    {.waits = APPROVAL_WORDS_WAITS_CHANNEL, .because = "this channel is switched off in its settings", .until = "it is switched on"},
    {.waits = APPROVAL_WORDS_WAITS_STOPPED, .because = "this channel is stopped, `alerts` says why", .until = "it runs again"},
    {.waits = APPROVAL_WORDS_WAITS_SWITCH, .because = "publishing is switched off", .until = "it is switched on"},
    {.waits = APPROVAL_WORDS_WAITS_KEY, .because = "the key of this channel is missing on the server",
     .until = "it is set"}};

static const char BY_A_PERSON[] = "this channel is not posted through its API, so somebody has to put it up there";

static const char *const LEFT_TO_A_PERSON[PUB_FOLLOW_HOLD_POSTED + 1] = {
    [PUB_FOLLOW_HOLD_TYPED] = "the number of the message online was typed by hand",
    [PUB_FOLLOW_HOLD_CHANNEL] = "Simple cannot change a post on this channel",
    [PUB_FOLLOW_HOLD_PLACE] = "it is not certain that the message online is where this channel posts now",
    [PUB_FOLLOW_HOLD_HAND] = "this channel is worked by hand now",
    [PUB_FOLLOW_HOLD_POSTED] = "a person posted this message by hand"};

static void put_waits(posting_view_buf *buf, uint8_t waits) {
    const char *until = NULL;
    for (uint32_t index = 0; index < sizeof WAITS / sizeof WAITS[0]; index++) {
        if ((waits & WAITS[index].waits) == 0) continue;
        posting_view_buf_cstr(buf, until == NULL ? "nothing goes out while " : ", and while ");
        posting_view_buf_cstr(buf, WAITS[index].because);
        until = until == NULL ? WAITS[index].until : "all of this has changed";
    }
    if (until == NULL) return;
    posting_view_buf_cstr(buf, "; when ");
    posting_view_buf_cstr(buf, until);
    posting_view_buf_cstr(buf, " in time, ");
}

static bool is_planned(const posting_when_plan *plan) {
    return plan->kind == POSTING_WHEN_PLAN_HELD || plan->kind == POSTING_WHEN_PLAN_TIME;
}

static void put_moment(posting_view_buf *buf, const posting_when_plan *plan) {
    if (!is_planned(plan)) return;
    posting_view_buf_cstr(buf, plan->kind == POSTING_WHEN_PLAN_HELD ? " with the week's batch, at the latest on " : " on ");
    posting_when_put_time(buf, &plan->leaves);
}

static void put_refusal_why(posting_view_buf *buf, const approval_words_will *will) {
    static const char refused[] = "Refused: ";
    const char *why = posting_view_reason_text(will->why);
    size_t same = 0;
    while (refused[same] != '\0' && why[same] == refused[same]) same++;
    if (will->is_lost != 0) posting_view_buf_cstr(buf, "a later look did not find the message on the channel.");
    else if (will->is_channel_too_long != 0) posting_view_buf_cstr(buf, goes_out_words(GOES_OUT_TOO_LONG));
    else posting_view_buf_cstr(buf, refused[same] == '\0' ? why + same : why);
}

static void put_refusal(posting_view_buf *buf, const approval_words_will *will) {
    posting_view_buf_cstr(buf, "nothing, `approve` refuses this post now: ");
    put_refusal_why(buf, will);
}

static bool is_said_already(const approval_words_will *will) {
    if (will->kind != APPROVAL_WORDS_CANNOT) return will->kind == APPROVAL_WORDS_NOT_ASKED;
    return will->why == POSTING_REASON_TOO_FEW_PICTURES || (will->why == POSTING_REASON_APPROVAL_REFUSED && will->is_lost == 0);
}

bool approval_words_put_refused(posting_view_buf *buf, const approval_words_will *will) {
    if (will->kind != APPROVAL_WORDS_CANNOT || is_said_already(will)) return false;
    put_refusal_why(buf, will);
    return true;
}

void approval_words_put_left(posting_view_buf *buf, pub_follow_hold hold) {
    posting_view_buf_cstr(buf, "Simple changes nothing online, a person has to change the post there: ");
    posting_view_buf_cstr(buf, LEFT_TO_A_PERSON[hold]);
}

static void put_change(posting_view_buf *buf, const approval_words_will *will, const posting_when_plan *plan) {
    posting_view_buf_cstr(buf, "the change goes out by itself ");
    if ((will->waits & APPROVAL_WORDS_WAITS_PAUSE) == 0) {
        posting_view_buf_cstr(buf, "at once");
        return;
    }
    posting_view_buf_cstr(buf, "when the pause that this channel asked for is over, at the earliest on ");
    posting_when_put_time(buf, &plan->leaves);
}

static void put_new(posting_view_buf *buf, const approval_words_will *will, const posting_when_plan *plan) {
    const bool by_hand = (will->waits & APPROVAL_WORDS_WAITS_PERSON) != 0;
    if (will->kind == APPROVAL_WORDS_NEEDS_SCHEDULE) {
        posting_view_buf_cstr(buf, "it still has to be scheduled");
    } else {
        posting_view_buf_cstr(buf, by_hand ? "it is planned by itself" : "it goes out by itself");
        put_moment(buf, plan);
    }
    if (by_hand) {
        posting_view_buf_cstr(buf, "; ");
        posting_view_buf_cstr(buf, BY_A_PERSON);
    }
}

void approval_words_put_after(posting_view_buf *buf, const approval_words_will *will, const posting_when_plan *plan) {
    if (is_said_already(will)) return;
    posting_view_buf_part(buf, POSTING_PART_AFTER, "after approve: ");
    put_waits(buf, will->waits);
    if (will->kind == APPROVAL_WORDS_CANNOT) put_refusal(buf, will);
    else if (will->kind == APPROVAL_WORDS_DOES_NOTHING) approval_words_put_left(buf, will->hold);
    else if (will->kind == APPROVAL_WORDS_CHANGES) put_change(buf, will, plan);
    else put_new(buf, will, plan);
    posting_lines_put_row_end(buf);
}

void approval_words_put_waits_for(posting_view_buf *buf, uint8_t waits, const posting_when_moment *moment) {
    const approval_words_will will = {.kind = APPROVAL_WORDS_GOES_OUT};
    if (waits == APPROVAL_WORDS_WAITS_NOT) return;
    put_waits(buf, waits);
    if (moment == NULL) {
        posting_view_buf_cstr(buf, "it goes out by itself at that time.");
        return;
    }
    const posting_when_plan plan = {.kind = POSTING_WHEN_PLAN_TIME, .leaves = *moment};
    put_new(buf, &will, &plan);
}

void approval_words_put_change_waits(posting_view_buf *buf, uint8_t waits) {
    const approval_words_will will = {.kind = APPROVAL_WORDS_CHANGES};
    if (waits == APPROVAL_WORDS_WAITS_NOT) return;
    put_waits(buf, waits);
    put_change(buf, &will, NULL);
}

const char *approval_words_by_person(void) {
    return BY_A_PERSON;
}

void approval_words_other_day(posting_view_buf *buf, const posting_when_moment *now, const posting_when_moment *then) {
    posting_view_buf_cstr(buf, "Refused: this post would now go out on ");
    posting_when_put_time(buf, now);
    posting_view_buf_cstr(buf, ", and the sheet you looked at said ");
    posting_when_put_day(buf, then);
    posting_view_buf_cstr(buf, ". Call show, read it, and approve with the new content_hash.");
}
