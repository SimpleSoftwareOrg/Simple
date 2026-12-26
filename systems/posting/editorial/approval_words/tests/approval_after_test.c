#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/approval_words/approval_words.h"

static const char AFTER_TIME[] = "Tuesday, 19 January 2027 at 12:00";

typedef struct after_row {
    approval_words_will will;
    uint8_t plan;
    uint8_t reserved[3];
    const char *said;
} after_row;

static const char *after_said(const after_row *row) {
    static char said[512];
    const posting_when_plan plan = {.leaves = {.utc = 1800349200, .year = 2027, .month = 1, .day = 19, .hour = 12, .weekday = 1, .is_local = 1},
                                    .kind = row->plan};
    posting_view_buf buf = {.data = said, .cap = sizeof said - 1u};
    memset(said, 0, sizeof said);
    approval_words_put_after(&buf, &row->will, &plan);
    return said;
}

static const after_row AFTER_NEW[] = {
    {.will = {.kind = APPROVAL_WORDS_NOT_ASKED}, .plan = POSTING_WHEN_PLAN_TIME, .said = ""},
    {.will = {.kind = APPROVAL_WORDS_NEEDS_SCHEDULE}, .said = "after approve: it still has to be scheduled\n"},
    {.will = {.kind = APPROVAL_WORDS_NEEDS_SCHEDULE}, .plan = POSTING_WHEN_PLAN_NO_TIME, .said = "after approve: it still has to be scheduled\n"},
    {.will = {.kind = APPROVAL_WORDS_NEEDS_SCHEDULE, .waits = APPROVAL_WORDS_WAITS_PERSON},
     .said = "after approve: it still has to be scheduled; this channel is not posted through its API, so somebody has to put it up there\n"},
    {.will = {.kind = APPROVAL_WORDS_GOES_OUT}, .plan = POSTING_WHEN_PLAN_TIME, .said = "after approve: it goes out by itself on @\n"},
    {.will = {.kind = APPROVAL_WORDS_GOES_OUT}, .plan = POSTING_WHEN_PLAN_HELD,
     .said = "after approve: it goes out by itself with the week's batch, at the latest on @\n"},
    {.will = {.kind = APPROVAL_WORDS_GOES_OUT, .waits = APPROVAL_WORDS_WAITS_PERSON}, .plan = POSTING_WHEN_PLAN_TIME,
     .said = "after approve: it is planned by itself on @; this channel is not posted through its API, so somebody has to put it up"
             " there\n"},
    {.will = {.kind = APPROVAL_WORDS_GOES_OUT, .waits = APPROVAL_WORDS_WAITS_SWITCH}, .plan = POSTING_WHEN_PLAN_TIME,
     .said = "after approve: nothing goes out while publishing is switched off; when it is switched on in time, it goes out by itself on @\n"},
    {.will = {.kind = APPROVAL_WORDS_NEEDS_SCHEDULE, .waits = APPROVAL_WORDS_WAITS_CHANNEL},
     .said = "after approve: nothing goes out while this channel is switched off in its settings; when it is switched on in time, it still has to be"
             " scheduled\n"},
    {.will = {.kind = APPROVAL_WORDS_GOES_OUT, .waits = APPROVAL_WORDS_WAITS_PLACE}, .plan = POSTING_WHEN_PLAN_TIME,
     .said = "after approve: nothing goes out while no place is set for this post, `route_ids_set` sets one; when that is done in time, it goes out by"
             " itself on @\n"},
    {.will = {.kind = APPROVAL_WORDS_NEEDS_SCHEDULE, .waits = APPROVAL_WORDS_WAITS_OLD},
     .said = "after approve: nothing goes out while the old message of this post may still be online, `alerts` says what to do; when it is gone in time, it"
             " still has to be scheduled\n"},
    {.will = {.kind = APPROVAL_WORDS_GOES_OUT, .waits = APPROVAL_WORDS_WAITS_SWITCH | APPROVAL_WORDS_WAITS_STOPPED}, .plan = POSTING_WHEN_PLAN_TIME,
     .said = "after approve: nothing goes out while this channel is stopped, `alerts` says why, and while publishing is switched off; when all of this"
             " has changed in time, it goes out by itself on @\n"},
};

static const after_row AFTER_LIVE[] = {
    {.will = {.kind = APPROVAL_WORDS_CHANGES}, .said = "after approve: the change goes out by itself at once\n"},
    {.will = {.kind = APPROVAL_WORDS_CHANGES}, .plan = POSTING_WHEN_PLAN_TIME, .said = "after approve: the change goes out by itself at once\n"},
    {.will = {.kind = APPROVAL_WORDS_CHANGES}, .plan = POSTING_WHEN_PLAN_HELD, .said = "after approve: the change goes out by itself at once\n"},
    {.will = {.kind = APPROVAL_WORDS_CHANGES, .waits = APPROVAL_WORDS_WAITS_STOPPED},
     .said = "after approve: nothing goes out while this channel is stopped, `alerts` says why; when it runs again in time, the change goes out by"
             " itself at once\n"},
    {.will = {.kind = APPROVAL_WORDS_CHANGES, .waits = APPROVAL_WORDS_WAITS_PAUSE}, .plan = POSTING_WHEN_PLAN_TIME,
     .said = "after approve: the change goes out by itself when the pause that this channel asked for is over, at the earliest on @\n"},
    {.will = {.kind = APPROVAL_WORDS_CHANGES, .waits = APPROVAL_WORDS_WAITS_PAUSE | APPROVAL_WORDS_WAITS_SWITCH}, .plan = POSTING_WHEN_PLAN_TIME,
     .said = "after approve: nothing goes out while publishing is switched off; when it is switched on in time, the change goes out by itself when"
             " the pause that this channel asked for is over, at the earliest on @\n"},
    {.will = {.kind = APPROVAL_WORDS_DOES_NOTHING, .hold = PUB_FOLLOW_HOLD_TYPED},
     .said = "after approve: Simple changes nothing online, a person has to change the post there: the number of the message online was typed by"
             " hand\n"},
    {.will = {.kind = APPROVAL_WORDS_DOES_NOTHING, .hold = PUB_FOLLOW_HOLD_CHANNEL},
     .said = "after approve: Simple changes nothing online, a person has to change the post there: Simple cannot change a post on this channel\n"},
    {.will = {.kind = APPROVAL_WORDS_DOES_NOTHING, .hold = PUB_FOLLOW_HOLD_PLACE},
     .said = "after approve: Simple changes nothing online, a person has to change the post there: it is not certain that the message online is where"
             " this channel posts now\n"},
    {.will = {.kind = APPROVAL_WORDS_DOES_NOTHING, .hold = PUB_FOLLOW_HOLD_HAND},
     .said = "after approve: Simple changes nothing online, a person has to change the post there: this channel is worked by hand now\n"},
    {.will = {.kind = APPROVAL_WORDS_DOES_NOTHING, .hold = PUB_FOLLOW_HOLD_POSTED},
     .said = "after approve: Simple changes nothing online, a person has to change the post there: a person posted this message by hand\n"},
};

static const after_row AFTER_REFUSED[] = {
    {.will = {.kind = APPROVAL_WORDS_CANNOT, .why = POSTING_REASON_APPROVAL_REFUSED}, .said = ""},
    {.will = {.kind = APPROVAL_WORDS_CANNOT, .why = POSTING_REASON_TOO_FEW_PICTURES}, .said = ""},
    {.will = {.kind = APPROVAL_WORDS_CANNOT, .why = POSTING_REASON_APPROVAL_REFUSED, .is_lost = 1},
     .said = "after approve: nothing, `approve` refuses this post now: a later look did not find the message on the channel.\n"},
    {.will = {.kind = APPROVAL_WORDS_CANNOT, .why = POSTING_REASON_FORBIDDEN_PRICE},
     .said = "after approve: nothing, `approve` refuses this post now: post text contains a forbidden price.\n"},
};

static const char *after_wanted(const char *said) {
    static char wanted[512];
    const char *mark = strchr(said, '@');
    posting_view_buf buf = {.data = wanted, .cap = sizeof wanted - 1u};
    memset(wanted, 0, sizeof wanted);
    if (mark == NULL) return said;
    posting_view_buf_raw(&buf, said, (size_t)(mark - said));
    posting_view_buf_cstr(&buf, AFTER_TIME);
    posting_view_buf_cstr(&buf, mark + 1);
    return wanted;
}

static void after_check(ctest_t *test, const after_row *rows, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK_EQ_STR(test, after_said(&rows[index]), after_wanted(rows[index].said));
}

static void t_a_new_post_leaves_by_itself_or_waits_for_schedule(ctest_t *test) {
    after_check(test, AFTER_NEW, sizeof AFTER_NEW / sizeof AFTER_NEW[0]);
}

static void t_a_change_goes_out_or_stays_with_a_person(ctest_t *test) {
    after_check(test, AFTER_LIVE, sizeof AFTER_LIVE / sizeof AFTER_LIVE[0]);
}

static void t_a_refusal_is_named_once_on_the_sheet(ctest_t *test) {
    after_check(test, AFTER_REFUSED, sizeof AFTER_REFUSED / sizeof AFTER_REFUSED[0]);
}

static void t_waits_for_and_by_person_share_the_words(ctest_t *test) {
    static char text[512];
    const posting_when_moment moment = {.utc = 1800349200, .year = 2027, .month = 1, .day = 19,
                                        .hour = 12, .weekday = 1, .is_local = 1};
    posting_view_buf buf = {.data = text, .cap = sizeof text - 1u};
    memset(text, 0, sizeof text);
    approval_words_put_waits_for(&buf, APPROVAL_WORDS_WAITS_NOT, &moment);
    CHECK_EQ_STR(test, text, "");
    approval_words_put_waits_for(&buf, APPROVAL_WORDS_WAITS_KEY, &moment);
    CHECK_EQ_STR(test, text,
                 "nothing goes out while the key of this channel is missing on the server; "
                 "when it is set in time, it goes out by itself on Tuesday, 19 January 2027 at 12:00");
    buf = (posting_view_buf){.data = text, .cap = sizeof text - 1u};
    memset(text, 0, sizeof text);
    approval_words_put_waits_for(&buf, APPROVAL_WORDS_WAITS_SWITCH, NULL);
    CHECK_EQ_STR(test, text,
                 "nothing goes out while publishing is switched off; "
                 "when it is switched on in time, it goes out by itself at that time.");
    CHECK_EQ_STR(test, approval_words_by_person(),
                 "this channel is not posted through its API, so somebody has to put it up there");
}

CTEST_SUITE("approval_after",
            {"a_new_post_leaves_by_itself_or_waits_for_schedule", t_a_new_post_leaves_by_itself_or_waits_for_schedule},
            {"a_change_goes_out_or_stays_with_a_person", t_a_change_goes_out_or_stays_with_a_person},
            {"a_refusal_is_named_once_on_the_sheet", t_a_refusal_is_named_once_on_the_sheet},
            {"waits_for_and_by_person_share_the_words", t_waits_for_and_by_person_share_the_words})
