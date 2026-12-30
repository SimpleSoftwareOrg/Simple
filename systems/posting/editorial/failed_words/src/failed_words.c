#include "systems/posting/editorial/failed_words/failed_words.h"

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/post_moves/post_moves.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

static bool is_old_in_the_way(uint8_t held_why) {
    return held_why == POSTING_APPROVAL_OLD_ONLINE || held_why == POSTING_APPROVAL_OLD_CAME || held_why == POSTING_APPROVAL_UNCLEAR;
}

static bool failed_words_came_too_late(core_str_t told) {
    return core_str_eq(told, core_str_from_cstr("not sent: its time passed too long ago; to send it, schedule it again"));
}

void failed_words_why(posting_view_buf *buf, const failed_words_case *item) {
    if (item->told.ptr != NULL && failed_words_came_too_late(item->told)) {
        posting_view_buf_cstr(buf, "its time passed too long ago");
    } else if (item->told.len > 0 && item->told.ptr != NULL) {
        posting_view_buf_plain(buf, item->told.ptr, item->told.len);
    } else if (item->actor == EDITORIAL_PUB_ACTOR_PERSON) {
        posting_view_buf_cstr(buf, "a person reported that it was not posted");
    } else if (item->actor == EDITORIAL_PUB_ACTOR_WORKER) {
        posting_view_buf_cstr(buf, "the desk run ended without posting it");
    } else if (item->http_status != 0) {
        posting_view_buf_cstr(buf, "the platform refused it with status ");
        posting_view_buf_u64(buf, item->http_status);
    } else if (is_old_in_the_way(item->held_why)) {
        posting_view_buf_cstr(buf, "Simple did not send it; an older message of this post may still be online, and a new text is not sent beside it");
    } else if (item->held_why != POSTING_CONTENT_NOT_HELD) {
        posting_view_buf_cstr(buf, "Simple did not send it, the reason is not known");
    } else {
        posting_view_buf_cstr(buf, "it was refused, no reason was given");
    }
}

static const lost_words_step FAILED_AGAIN = {
    .sends = POSTING_SENDS,
    .action = "withdraw",
    .todo = "look at it with show, then withdraw it, call edit, approve it and schedule it again; or only withdraw it"};
static const lost_words_step FAILED_AGAIN_SHOW = {
    .sends = POSTING_SENDS,
    .action = "withdraw",
    .todo = "withdraw it, call edit, approve it and schedule it again; or only withdraw it"};
static const lost_words_step FAILED_COMPOSE = {
    .sends = POSTING_SENDS,
    .action = "withdraw", .todo = "withdraw it; to post it all the same, write it with compose"};
static const lost_words_step FAILED_ONLINE = {
    .sends = POSTING_SENDS,
    .action = "withdraw",
    .todo = "look at it with show, then withdraw it, which takes back the post that is online, call edit,"
            " approve it and schedule it again"};
static const lost_words_step FAILED_ONLINE_SHOW = {
    .sends = POSTING_SENDS,
    .action = "withdraw",
    .todo = "withdraw it, which takes back the post that is online, call edit, approve it and schedule it again"};

static lost_words_step failed_words_pick_form(const lost_words_step *list_step, const lost_words_step *show_step,
                                              bool is_show) {
    return is_show ? *show_step : *list_step;
}

__attribute__((noinline)) static lost_words_step failed_words_pick(const posting_content_state *content,
                                         const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t post_state, bool is_show) {
    const lost_words_step settle = lost_words_settle(content, post_id);
    posting_content_approval found;
    if (settle.pub_id != NULL) return settle;
    if (post_state != EDITORIAL_POST_SCHEDULED_STATE) return lost_words_next(content, post_id, post_state);
    if (!posting_content_approval_of(content, post_id, &found)) {
        return failed_words_pick_form(&FAILED_AGAIN, &FAILED_AGAIN_SHOW, is_show);
    }
    if (post_moves_is_online(&found)) return failed_words_pick_form(&FAILED_ONLINE, &FAILED_ONLINE_SHOW, is_show);
    return found.route_why == POSTING_APPROVAL_NO_ROUTE
               ? FAILED_COMPOSE
               : failed_words_pick_form(&FAILED_AGAIN, &FAILED_AGAIN_SHOW, is_show);
}

lost_words_step failed_words_next(const posting_content_state *content,
                                  const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t post_state) {
    return failed_words_pick(content, post_id, post_state, false);
}

lost_words_step failed_words_next_shown(const posting_content_state *content,
                                        const uint8_t post_id[EDITORIAL_ID_BYTES], uint8_t post_state) {
    return failed_words_pick(content, post_id, post_state, true);
}

failed_words_way failed_words_way_of(const posting_content_state *content, const uint8_t post_id[EDITORIAL_ID_BYTES],
                                     uint8_t post_state, core_str_t told) {
    const lost_words_step step = failed_words_next(content, post_id, post_state);
    if (step.todo == FAILED_ONLINE.todo) return FAILED_WORDS_SEND_AGAIN_ONLINE;
    if (step.todo != FAILED_AGAIN.todo) return FAILED_WORDS_OTHER_WAY;
    return core_str_eq(told, core_str_from_cstr(FAILED_AGAIN.todo)) || core_str_eq(told, core_str_from_cstr(FAILED_AGAIN_SHOW.todo))
               ? FAILED_WORDS_SEND_AGAIN
               : FAILED_WORDS_OTHER_WAY;
}

void failed_words_put_show(posting_view_buf *buf, const failed_words_case *item, const lost_words_step *step) {
    posting_view_buf_part(buf, POSTING_PART_REASON, "not sent: ");
    failed_words_why(buf, item);
    posting_lines_put_row_end(buf);
    posting_view_buf_part_cstr(buf, POSTING_PART_DO, "do: ", step->todo);
    posting_view_buf_mark_step(buf, step->action);
    posting_lines_put_row_end(buf);
}
