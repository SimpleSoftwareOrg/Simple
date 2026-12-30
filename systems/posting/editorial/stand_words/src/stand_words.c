#include "lib/base/core/str.h"
#include "systems/posting/editorial/stand_words/stand_words.h"

static const char APPROVE_AFTER_PLACE[] = "if the old text is right, or you correct it there by hand, call reject; if the destination was changed by mistake,"
                                          " set it again with route_ids_set, that holds for every post that goes there; then approve the new text";
static const char EDIT_AFTER_PLACE[] = "the old post stays online; if its text is wrong, correct it there by hand; if the destination was changed by"
                                       " mistake, set it again with route_ids_set, that holds for every post that goes there; then edit and approve;"
                                       " this notice stays until the event is over";
static const char DROP_OR_WITHDRAW[] = "if the old text is right, or you correct it there by hand, call reject; if it is wrong, call withdraw to take it down,"
                                       " then edit, approve and, when the event is public, schedule";
static const char DROP_OR_DELETE[] = "if the old text is right, or you correct it there by hand, call reject; if it is wrong, call withdraw and do what its"
                                     " answer says; then edit, approve and, when the event is public, schedule";
static const char DROP[] = "if its text is wrong, correct it there by hand; then call reject";
static const char CORRECT[] = "correct the text there by hand, then call resolve with outcome \"online\"";
static const char CORRECT_OR_WITHDRAW[] = "correct the text there by hand, then call resolve with outcome \"online\"; or call withdraw to take it down, then"
                                          " edit, approve and schedule it: it goes out as a new post";
static const char CORRECT_OR_DELETE[] = "correct the text there by hand, then call resolve with outcome \"online\"; or delete it there by hand, call withdraw"
                                        " and do what its answer says, then edit, approve and schedule it: it goes out as a new post";
static const char CORRECT_OR_END[] = "correct the text there by hand, then call resolve with outcome \"online\"; or call withdraw to take it down";
static const char CORRECT_OR_END_THERE[] = "correct the text there by hand, then call resolve with outcome \"online\"; or delete it there by hand, call"
                                           " withdraw and do what its answer says";
static const char ASK_AGAIN[] = "call withdraw: the channel is asked once more to delete the old message; if it refuses again, delete it there by hand and do"
                                " what the answer says";
static const char REPLACE_OR_WITHDRAW[] = "look at it with show, then approve it: it replaces the old text there; or call withdraw to take the old post down";
static const char REPLACE_OR_DELETE[] = "look at it with show, then approve it: it replaces the old text there; or, if the old post should not stay online,"
                                        " call withdraw, delete it there by hand and do what the answer says";
static const char STAYS_OR_WITHDRAW[] = "the old post stays online; if its text is wrong, correct it there by hand, or call withdraw to take it down, then"
                                        " edit, approve and schedule it: it goes out as a new post; this notice stays until the event is over";
static const char STAYS_OR_DELETE[] = "the old post stays online; if its text is wrong, correct it there by hand, or call withdraw and do what its answer"
                                      " says, then edit, approve and schedule it: it goes out as a new post; this notice stays until the event is over";
static const char STAYS[] = "the old post stays online; if its text is wrong, correct it there by hand; this notice stays until the event is over";
static const char APPROVE_TYPED[] = "look at it with show, then approve it; Simple does not change the old post, so correct it there by hand and call resolve"
                                    " with outcome \"online\" as `alerts` says";

static const char WEEK_AFTER_PLACE[] = "read the post: if its text is now wrong, correct it there by hand; if the destination was changed by mistake, set it"
                                       " again with route_ids_set, that holds for every post that goes there; then edit and approve; this row ends with"
                                       " its week";
static const char WEEK_BY_HAND[] = "read the post: if its text is now wrong, correct it there by hand; this row ends with its week";

static const char WEEK_AFTER_ANSWER[] = "first settle the last change of this post, as the row with resolve says; then this row says what to do";

static const stand_words_step WEEK_ROWS[] = {{.row = POST_STEP_ROW_ANSWER_LOST, .action = "show", .todo = WEEK_AFTER_ANSWER},
                                             {.row = POST_STEP_ROW_PLACE_MOVED_STAYS, .action = "show", .todo = WEEK_AFTER_PLACE, .sends = POSTING_SENDS},
                                             {.row = POST_STEP_ROW_NEW_VERSION, .when = {[POST_STEP_NUMBER] = POST_STEP_NUMBER_TYPED}, .action = "show",
                                              .todo = WEEK_BY_HAND},
                                             {.row = POST_STEP_ROW_STAYS, .action = "show", .todo = WEEK_BY_HAND}};

static const stand_words_step ROWS[] = {
    {.row = POST_STEP_ROW_ASK_AGAIN, .action = "withdraw", .todo = ASK_AGAIN},
    {.row = POST_STEP_ROW_CHANGE_REFUSED, .when = {[POST_STEP_PLACE] = POST_STEP_PLACE_MOVED | POST_STEP_PLACE_NONE}, .action = "resolve", .todo = CORRECT},
    {.row = POST_STEP_ROW_CHANGE_REFUSED,
     .when = {[POST_STEP_DELETES] = POST_STEP_YES, [POST_STEP_EVENT] = POST_STEP_EVENT_AHEAD | POST_STEP_EVENT_HIDDEN},
     .action = "resolve",
     .todo = CORRECT_OR_WITHDRAW, .sends = POSTING_SENDS},
    {.row = POST_STEP_ROW_CHANGE_REFUSED,
     .when = {[POST_STEP_EVENT] = POST_STEP_EVENT_AHEAD | POST_STEP_EVENT_HIDDEN},
     .action = "resolve",
     .todo = CORRECT_OR_DELETE, .sends = POSTING_SENDS},
    {.row = POST_STEP_ROW_CHANGE_REFUSED, .when = {[POST_STEP_DELETES] = POST_STEP_YES}, .action = "resolve", .todo = CORRECT_OR_END},
    {.row = POST_STEP_ROW_CHANGE_REFUSED, .action = "resolve", .todo = CORRECT_OR_END_THERE},
    {.row = POST_STEP_ROW_PLACE_MOVED, .when = {[POST_STEP_TEXT] = POST_STEP_TEXT_DRAFT}, .action = "reject", .todo = APPROVE_AFTER_PLACE,
     .sends = POSTING_SENDS},
    {.row = POST_STEP_ROW_PLACE_MOVED,
     .when = {[POST_STEP_TEXT] = POST_STEP_TEXT_APPROVED, [POST_STEP_EVENT] = POST_STEP_EVENT_HIDDEN | POST_STEP_EVENT_COMPLETED},
     .action = "reject",
     .todo = DROP},
    {.row = POST_STEP_ROW_PLACE_MOVED_STAYS,
     .when = {[POST_STEP_EVENT] = POST_STEP_EVENT_AHEAD | POST_STEP_EVENT_BEGUN | POST_STEP_EVENT_COMPLETED},
     .action = "show",
     .todo = EDIT_AFTER_PLACE, .sends = POSTING_SENDS},
    {.row = POST_STEP_ROW_EVENT_HIDDEN,
     .when = {[POST_STEP_MESSAGE] = POST_STEP_MESSAGE_ONLINE},
     .action = "show",
     .todo = "publish it there first; then edit and approve", .sends = POSTING_SENDS},
    {.row = POST_STEP_ROW_CANNOT_CHANGE,
     .when = {[POST_STEP_TEXT] = POST_STEP_TEXT_DRAFT, [POST_STEP_EVENT] = POST_STEP_EVENT_BEGUN | POST_STEP_EVENT_COMPLETED},
     .action = "reject",
     .todo = DROP},
    {.row = POST_STEP_ROW_CANNOT_CHANGE,
     .when = {[POST_STEP_TEXT] = POST_STEP_TEXT_APPROVED, [POST_STEP_EVENT] = POST_STEP_EVENT_HIDDEN | POST_STEP_EVENT_COMPLETED},
     .action = "reject",
     .todo = DROP},
    {.row = POST_STEP_ROW_CANNOT_CHANGE,
     .when = {[POST_STEP_TEXT] = POST_STEP_TEXT_DRAFT, [POST_STEP_DELETES] = POST_STEP_YES},
     .action = "reject",
     .todo = DROP_OR_WITHDRAW, .sends = POSTING_SENDS},
    {.row = POST_STEP_ROW_CANNOT_CHANGE, .when = {[POST_STEP_TEXT] = POST_STEP_TEXT_DRAFT}, .action = "reject", .todo = DROP_OR_DELETE, .sends = POSTING_SENDS},
    {.row = POST_STEP_ROW_APPROVE_CHANGE,
     .when = {[POST_STEP_CHANGES] = POST_STEP_YES, [POST_STEP_DELETES] = POST_STEP_YES},
     .action = "approve",
     .todo = REPLACE_OR_WITHDRAW, .sends = POSTING_SENDS},
    {.row = POST_STEP_ROW_APPROVE_CHANGE, .when = {[POST_STEP_CHANGES] = POST_STEP_YES}, .action = "approve", .todo = REPLACE_OR_DELETE,
     .sends = POSTING_SENDS},
    {.row = POST_STEP_ROW_APPROVE_CHANGE, .when = {[POST_STEP_NUMBER] = POST_STEP_NUMBER_TYPED}, .action = "approve", .todo = APPROVE_TYPED},
    {.row = POST_STEP_ROW_STAYS,
     .when = {[POST_STEP_EVENT] = POST_STEP_EVENT_AHEAD, [POST_STEP_DELETES] = POST_STEP_YES},
     .action = "show",
     .todo = STAYS_OR_WITHDRAW, .sends = POSTING_SENDS},
    {.row = POST_STEP_ROW_STAYS, .when = {[POST_STEP_EVENT] = POST_STEP_EVENT_AHEAD}, .action = "show", .todo = STAYS_OR_DELETE, .sends = POSTING_SENDS},
    {.row = POST_STEP_ROW_STAYS,
     .when = {[POST_STEP_EVENT] = POST_STEP_EVENT_BEGUN | POST_STEP_EVENT_COMPLETED},
     .action = "show",
     .todo = STAYS}
};

const stand_words_step *stand_words_rows(size_t *count) {
    *count = sizeof ROWS / sizeof ROWS[0];
    return ROWS;
}

const stand_words_step *stand_words_of(const post_step_facts *facts) {
    const post_step_row *row = post_step_of(facts);
    uint8_t value[POST_STEP_FACTS];
    if (row == NULL) return NULL;
    post_step_values(facts, value);
    for (size_t index = 0; index < sizeof ROWS / sizeof ROWS[0]; index++) {
        if (ROWS[index].row == row->number && post_step_fits(ROWS[index].when, value)) return &ROWS[index];
    }
    return NULL;
}

const stand_words_step *stand_words_of_week(const post_step_facts *facts) {
    post_step_facts outdated = *facts;
    const post_step_row *row;
    outdated.value[POST_STEP_TEXT] = POST_STEP_TEXT_OUTDATED;
    if (facts->value[POST_STEP_RECORD] == POST_STEP_RECORD_WAITS) outdated.value[POST_STEP_RECORD] = POST_STEP_RECORD_NONE;
    row = post_step_of(&outdated);
    for (size_t index = 0; row != NULL && index < sizeof WEEK_ROWS / sizeof WEEK_ROWS[0]; index++) {
        if (WEEK_ROWS[index].row == row->number && post_step_fits(WEEK_ROWS[index].when, outdated.value)) return &WEEK_ROWS[index];
    }
    return NULL;
}

static const char *why_unchanged(const post_step_facts *facts) {
    if (facts->value[POST_STEP_CAN_EDIT] == POST_STEP_NO) {
        return facts->value[POST_STEP_PLACE] == POST_STEP_PLACE_SAME
                   ? "this channel cannot change a post that is online"
                   : "this channel cannot change a post that is online, and the old post is at the old destination, where Simple deletes nothing";
    }
    if (facts->value[POST_STEP_NUMBER] == POST_STEP_NUMBER_TYPED) return "Simple does not change a message whose number was typed by hand";
    if (facts->value[POST_STEP_PLACE] == POST_STEP_PLACE_MOVED) return "this channel has another destination since then, so Simple cannot change the old post";
    if (facts->value[POST_STEP_PLACE] == POST_STEP_PLACE_NONE) return "this channel has no destination any more, so Simple cannot change the old post";
    return NULL;
}

const char *stand_words_why(const post_step_facts *facts) {
    const post_step_row *row = post_step_of(facts);
    if (row == NULL || row->number == POST_STEP_ROW_CHANGE_REFUSED || row->number == POST_STEP_ROW_APPROVE_CHANGE) return NULL;
    if (row->number == POST_STEP_ROW_ASK_AGAIN) return "the new text cannot go out any more";
    if (row->number == POST_STEP_ROW_EVENT_HIDDEN) return "the event is not published in the calendar";
    return why_unchanged(facts);
}

bool stand_words_changes_by_hand(const post_step_facts *facts) {
    return facts->value[POST_STEP_NUMBER] == POST_STEP_NUMBER_TYPED || facts->value[POST_STEP_EVENT] == POST_STEP_EVENT_COMPLETED;
}

bool stand_words_by_hand(const stand_words_step *step) {
    return core_str_find(core_str_from_cstr(step->todo), core_str_from_cstr("there by hand")) != CORE_NPOS;
}
